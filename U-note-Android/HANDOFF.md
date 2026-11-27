# U-Note-Android — Handoff Document

Этот документ отражает текущую архитектуру, контракты совместимости и завершённый прогресс разработки Android-клиента **U-Note-Android**.

---

## 1. Текущий прогресс и окружение

- **Рабочая директория проекта:** `/home/uventus/.local/share/plasma/plasmoids/U-Notes/U-note-Android` *(находится внутри репозитория десктопного виджета, наружная папка `plasmoids/U-note-Android` удалена)*.
- **Application ID / Namespace:** `com.unotes.android`
- **ОС и тулчейн:** CachyOS Linux, `jdk17-openjdk` (`/usr/lib/jvm/java-17-openjdk`), `gradle`, Android SDK в `/home/uventus/Android/Sdk` (`platform-tools`, `platforms;android-35`, `build-tools;35.0.0`).
- **Команда сборки и проверки:**
  ```fish
  cd /home/uventus/.local/share/plasma/plasmoids/U-Notes/U-note-Android
  env JAVA_HOME=/usr/lib/jvm/java-17-openjdk ./gradlew assembleDebug
  ```
  *(В `app/build.gradle.kts` используется `compileSdk = 35`, `minSdk = 26`, `targetSdk = 35`, Java/Kotlin target `17`, включён `buildConfig = true`.)*

### Статус этапов: Шаги 1–5 завершены и проверены
- **Шаг 1 (Каркас проекта):** настроены `settings.gradle.kts`, `build.gradle.kts`, `gradle/libs.versions.toml` (`AGP 8.5.2`, `Kotlin 2.0.20`, `KSP 2.0.20-1.0.25`, `Compose BOM 2024.09.02`, `Room 2.6.1`, `AppAuth 0.11.1`, `OkHttp 4.12.0`, `WorkManager 2.9.1`, `Kotlinx Serialization 1.7.3`, `Security Crypto 1.1.0-alpha06`, `Coil 2.7.0`), `AndroidManifest.xml` (`INTERNET`, `ACCESS_NETWORK_STATE`), `MainActivity.kt` (`enableEdgeToEdge()`).
- **Шаг 2 (Модели данных и Room БД):** создан локальный слой (`NoteModels.kt`, `Entities.kt`, `NoteDao.kt`, `UNotesDatabase.kt`, `NoteJsonMapper.kt`, `ImageCache.kt`).
- **Шаг 3 (OAuth 2.0 + PKCE и безопасное хранение токенов):** реализованы `TokenStorage.kt` и `AuthManager.kt`, настроена передача `google.oauth.client.id` из `local.properties` через `BuildConfig` и `manifestPlaceholders["appAuthRedirectScheme"]` (без хардкода Client ID в репозитории).
- **Шаг 4 (Google Drive REST API v3 и движок синхронизации):** реализованы `GoogleDriveApi.kt`, `SyncEngine.kt` и `SyncWorker.kt`.
- **Шаг 5 (Jetpack Compose UI, Material 3):** реализованы `NotesViewModel.kt`, `NotesGridScreen.kt`, `NoteEditorScreen.kt`, `AccountSheet.kt` и маршрутизация в `MainActivity.kt`.
- **Проверка:** `./gradlew assembleDebug` проходит успешно (`BUILD SUCCESSFUL`), логин через Google на устройстве проверен и работает.

---

## 2. Конфигурация OAuth 2.0 для Open-Source

- Client ID **не хранится в исходном коде** — он задаётся в игнорируемом Git файле `U-note-Android/local.properties` (перечислен в `.gitignore`):
  ```properties
  sdk.dir=/home/uventus/Android/Sdk
  google.oauth.client.id=<CLIENT_ID_PREFIX>.apps.googleusercontent.com
  ```
- В `app/build.gradle.kts` значение `google.oauth.client.id` читается на этапе сборки:
  - пробрасывается в `BuildConfig.GOOGLE_OAUTH_CLIENT_ID`;
  - преобразуется в `manifestPlaceholders["appAuthRedirectScheme"] = "com.googleusercontent.apps.<CLIENT_ID_PREFIX>"` (или fallback `"com.unotes.android"`, если ключ не задан, чтобы свежий клон с GitHub собирался без падений);
  - для Google Cloud Console (Android OAuth Client ID) используются `packageName = "com.unotes.android"` и SHA-1 ключа подписи (debug SHA-1 из `~/.android/debug.keystore`, для release-сборок нужно отдельно добавить SHA-1 release-ключа).

---

## 3. Архитектура и реализованные файлы (`app/src/main/java/com/unotes/android/`)

### Локальный слой и доменные модели (Шаг 2)
1. **`domain/model/NoteModels.kt`** — `NotePalette` (7 цветов: `#FFF59D`, `#C8E6C9`, `#BBDEFB`, `#E1BEE7`, `#FFCCBC`, `#F8BBD0`, `#CFD8DC`), `SyncStatus`, `SyncOperation`, `Note`, `NoteAttachment`, `SyncQueueEntry`, `DriveNoteDto` / `DriveNoteImageDto` (`schemaVersion = 1`), `currentUtcIso()`, `mimeTypeForFileName()`.
2. **`data/local/Entities.kt`** — `NoteEntity`, `AttachmentEntity` (`ON DELETE CASCADE`), `SyncQueueEntity`, `NoteWithAttachments`, мапперы `toDomain()` / `toEntity()`.
3. **`data/local/NoteDao.kt`** — `observeActiveNotes()`, `getActiveNotes()`, `getNoteById()`, `getNoteByDriveFileId()`, `getAttachmentById()`, `saveLocalNote()`, `upsertRemoteNote()`, `markNoteTrashed()`, `removeAttachment()`, `setNoteSyncCompleted()`, `setNoteSyncError()`, `setAttachmentDriveFileId()`, `updateAttachmentLocalPath()`, `resetDriveLinksForLogout()`, `pendingOperations()` (приоритет `UPLOAD_IMAGE` → `UPSERT_NOTE` → `TRASH_IMAGE` → `TRASH_NOTE`).
4. **`data/local/UNotesDatabase.kt`** — Room-синглтон (`unotes.db`, `version = 1`, `exportSchema = false`).
5. **`data/local/NoteJsonMapper.kt`** — `serializeToDriveJson()` и `parseFromDriveJson()`.
6. **`data/local/ImageCache.kt`** — хранение изображений в `context.filesDir/images/` (`img_<uuid>.<ext>`), `importFromUri()`, `fileForAttachment()`, `deleteFile()`.

### Авторизация (Шаг 3)
7. **`data/auth/TokenStorage.kt`**:
   - Хранение `access_token`, `refresh_token`, `expires_at`, `user_email`, `user_name`, `drive_folder_id`, `last_sync_at` в `EncryptedSharedPreferences` (`MasterKey` `AES256_GCM` + `AES256_SIV` / `AES256_GCM`).
   - Восстановление хранилища при сбое Android Keystore (`GeneralSecurityException` / `IOException`).
8. **`data/auth/AuthManager.kt`**:
   - Синглтон `getInstance(context)` на базе `net.openid:appauth` (`AuthorizationService`), использует `BuildConfig.GOOGLE_OAUTH_CLIENT_ID` **без `client_secret`**.
   - `createAuthorizationIntent()`: `ResponseTypeValues.CODE`, PKCE (`CodeVerifierUtil.generateRandomCodeVerifier()`, `S256`), `scope = "https://www.googleapis.com/auth/drive.file"`, `.setPrompt("consent")` (отдельным методом билдера, так как AppAuth запрещает передавать `prompt` через `setAdditionalParameters`) и `setAdditionalParameters(mapOf("access_type" to "offline"))`.
   - `getValidAccessToken(forceRefresh, failedAccessToken)`: обновление токена через `refresh_token` под `Mutex` с защитой от дублирующих refresh при параллельных `401`. При `TYPE_OAUTH_TOKEN_ERROR` очищает сессию, при сетевой ошибке бросает `IOException`.
   - `signOut()`: best-effort отзыв токена на `https://oauth2.googleapis.com/revoke` и очистка `TokenStorage`.

### Сеть и синхронизация (Шаг 4)
9. **`data/remote/GoogleDriveApi.kt`**:
   - На `OkHttp` + `kotlinx.serialization`: `fetchUserInfo()` (`drive/v3/about`), `findFolder()`, `createFolder()`, `listFiles()` (пагинация), `downloadFile()`, `uploadMultipartFile()` (`multipart/related`), `trashFile()` (404 считается успехом).
   - Автоматический однократный retry после `401` с принудительным refresh токена; исключения `DriveAuthException` и `DriveApiException`.
10. **`data/sync/SyncEngine.kt`**:
    - Синглтон `getInstance(context)`, `StateFlow<SyncStateSnapshot>`, защита цикла `syncNow()` через `Mutex` и `syncRequestedWhileRunning`.
    - Поиск/создание папки `"U-notes"`, последовательная обработка `NoteDao.pendingOperations()` (с пересозданием файла заметки при `404` на `PATCH`), пагинация `listFiles`, LWW-слияние конфликтов (`resolveConflict` по `updatedAt`/`modifiedTime` и `dirty`), удаление заметок/картинок, убранных на Drive, и догрузка отсутствующих изображений в `ImageCache`.
11. **`data/sync/SyncWorker.kt`**:
    - `CoroutineWorker` для `WorkManager` (`NetworkType.CONNECTED`, `BackoffPolicy.EXPONENTIAL` до 3 попыток).
    - Методы `enqueueOneTimeSync(context)`, `schedulePeriodicSync(context, intervalMinutes = 15L)`, `cancelAll(context)`.

### Пользовательский интерфейс (Шаг 5)
12. **`ui/viewmodel/NotesViewModel.kt`** — `AndroidViewModel`, объединяет `observeActiveNotes()`, `authManager.authState` и `syncEngine.syncState` в `StateFlow<NotesUiState>`, запускает начальный и периодический синк при активной сессии, debounce-синк (`1500 мс`) после локальных правок, импорт/очистку картинок и полный `signOut()`.
13. **`ui/screens/NotesGridScreen.kt`** — шапка `"U-NOTES"`, индикатор синка, кнопка аккаунта с бейджем статуса, баннер ошибок, `LazyVerticalStaggeredGrid` с карточкой `"ADD NOTE"` и цветными карточками заметок (верхняя полоса цвета, тонировка, превью через Coil, статус синка).
14. **`ui/screens/NoteEditorScreen.kt`** — экран создания/редактирования заметки: 7 цветов `NotePalette`, `BackHandler` с очисткой несохранённых картинок, диалог удаления в корзину, Photo Picker (`PickMultipleVisualMedia`) и лента превью с удалением вложений.
15. **`ui/screens/AccountSheet.kt`** — Material 3 `ModalBottomSheet` для входа через Google, отображения email/имени, времени последней синхронизации, кнопок **Sync Now** и **Sign Out**.
16. **`MainActivity.kt`** — `UNotesTheme` (Material 3 + Dynamic Color на Android 12+), переключение между сеткой и редактором, `AccountSheet` и `ActivityResultContracts.StartActivityForResult` для OAuth.

---

## 4. Контракт совместимости с десктопным виджетом `U-Notes`
- **Папка на Google Drive:** `"U-notes"` в корне Drive.
- **Файлы заметок:** `note_<uuid>.json` (`schemaVersion: 1`), изображения: `img_<uuid>.<ext>` загружаются **до** `note_<uuid>.json`, чтобы в массиве `images` присутствовал актуальный `driveFileId`.
- **Удаление:** мягкое (`trashed: true`), а не безвозвратное.
- **Конфликты:** Last-Write-Wins (LWW) по `updatedAt` / `remoteModifiedTime` с приоритетом локальных правок при `dirty == true` и `localUpdated >= remoteUpdated`.

---

## 5. Что можно улучшить дальше (опционально)
- Добавить `U-note-Android/local.properties.example` с шаблоном `google.oauth.client.id=...` для контрибьюторов на GitHub.
- Добавить release signing config и зарегистрировать release SHA-1 в Google Cloud Console перед публикацией релизного APK.
- При необходимости добавить съёмку с камеры (`TakePicture` + `FileProvider`) и unit-тесты для `SyncEngine` / `NoteJsonMapper`.
