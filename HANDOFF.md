# U-Notes — Handoff Document

Этот документ предназначен для передачи разработки виджета **U-Notes** (KDE Plasma 6, Wayland-native) следующему ИИ-агенту.

**Корень проекта:** `/home/uventus/.local/share/plasma/plasmoids/U-Notes`  
**Оболочка пользователя:** `fish`  
**Текущий режим работы виджета:** Этап 2 завершён — виджет полностью работает локально как автономный Plasma 6 QML-пакет (`package/`), а C++ бэкенд для Google Drive (`src/` + `tests/`) уже написан, скомпилирован и покрыт unit-тестами, но временно отвязан от QML UI до Этапа 3.

---

## 1. Архитектура проекта

Проект организован как CMake-репозиторий, содержащий Plasma 6 KPackage (`package/`), нативный C++ QML-модуль `org.kde.unotes.private` (`src/`) и набор модульных тестов `Qt6::Test` (`tests/`).

### QML и Plasma-пакет (`package/`)
- `package/metadata.json` — манифест `Plasma/Applet` (`Id: org.kde.plasma.unotes`, `X-Plasma-API-Minimum-Version: "6.0"`).
- `package/contents/config/config.qml` — категория настроек (`ConfigGeneral.qml`).
- `package/contents/config/main.xml` — схема `KConfigXT` (`syncIntervalMinutes`, `autoSyncEnabled`, `clientId`, `clientSecret`, `driveFolderId`, `userEmail`, `userName`, `lastSyncIso`).
- `package/contents/ui/main.qml` — корневой `PlasmoidItem` (`preferredRepresentation` на рабочем столе `Planar` сразу показывает сетку, на панели — `compactRepresentation` иконкой с popup). Сейчас использует локальный `ListModel` (`id: localNotesModel`) и `NotesStorage.js`.
- `package/contents/ui/NotesGridView.qml` — шапка (`"U-NOTES"` + кнопка аккаунта `user-identity` с красным индикатором неавторизованного состояния) и прокручиваемая сетка (`PlasmaComponents3.ScrollView` с `ScrollBar.vertical.policy: AlwaysOn` + `GridView`).
- `package/contents/ui/AddNoteCard.qml` — постоянная первая карточка сетки с иконкой `+` (`list-add`) и подписью `"ADD NOTE"`.
- `package/contents/ui/NoteCard.qml` — карточка заметки на базе `Kirigami.ShadowedRectangle` с цветной верхней полосой, тонировкой фона, миниатюрой первого изображения (`Image.PreserveAspectCrop`), заголовком, сниппетом текста, датой и иконкой статуса синка.
- `package/contents/ui/NoteEditor.qml` — **активный** оверлей-редактор, плавно открывающийся поверх сетки (`opacity` + `scale`), с панелью действий (`go-previous`, `insert-image`, `edit-delete`, `Cancel`, `Save`), палитрой из 7 цветов, крупным заголовком, `TextArea` в `ScrollView`, `FileDialog` + `org.kde.kquickimageeditor.ImageDocument` для локального копирования картинок и лентой превью с кнопкой удаления (`×`).
- `package/contents/ui/NotesStorage.js` — обёртка над `QtQuick.LocalStorage` (`UNotesLocalCache`), хранящая заметки и JSON-список путей локальных картинок (`images_json`).
- `package/contents/ui/AccountDialog.qml` — **сейчас заглушка** о локальном режиме кэша (на Этапе 3 нужно вернуть форму импорта `client_secret_*.json`, поля `Client ID`/`Client Secret`, кнопки входа/выхода и синка).
- `package/contents/ui/ConfigGeneral.qml` — **сейчас упрощённая страница** без привязки к `BackendFacade`.
- `package/contents/ui/NoteEditorView.qml` и `package/contents/ui/NoteEditorWindow.qml` — заготовки из раннего прототипа для `StackView` и отдельного Wayland-окна (`Kirigami.ApplicationWindow`); в текущем `main.qml` не используются (заменены оверлеем `NoteEditor.qml`), но могут пригодиться при желании добавить «открепление в отдельное окно».

### Нативный C++ QML-плагин (`src/`, URI: `org.kde.unotes.private`)
- `CMakeLists.txt` и `src/CMakeLists.txt` — сборка через `ECM 6`, `Qt6` (`Core`, `Gui`, `Network`, `Quick`, `Sql`, `Test`), `KF6` (`Config`, `CoreAddons`, `I18n`, `Package`, `Wallet`), `Plasma`. Опции `-DUNOTES_DEFAULT_CLIENT_ID` и `-DUNOTES_DEFAULT_CLIENT_SECRET`.
- `src/NoteTypes.h` — структуры `NoteItem`, `NoteAttachment`, `SyncQueueEntry`, `DriveFileMetadata`, функции сериализации/парсинга JSON заметок (`schemaVersion: 1`) для Google Drive.
- `src/AuthManager.h/.cpp` — OAuth 2.0 Authorization Code + PKCE (`S256`) через системный браузер (`QDesktopServices::openUrl`), одноразовый `QTcpServer` на `127.0.0.1:0` для `/callback`, парсинг `client_secret_*.json`, хранение `access_token` / `refresh_token` в `KWallet::Wallet` (`NetworkWallet`, папка `"U-Notes"`), хранение `clientId`/`clientSecret`/`userEmail`/`userName` в `KConfig` (`unotesrc`), авто-refresh токена с очередью ожидающих колбэков.
- `src/DriveClient.h/.cpp` — интерфейс `IDriveClient` и реализация `DriveClient` на `QNetworkAccessManager` для Google Drive REST API v3 (`fetchUserInfo`, `findFolder`, `createFolder`, `listFiles`, `downloadFile`, `uploadMultipartFile` через `QHttpMultiPart::RelatedType`, `trashFile`), автоматический однократный retry после `401` с форсированным refresh токена.
- `src/LocalDatabase.h/.cpp` — SQLite база (`~/.local/share/u-notes/unotes.db`) с таблицами `notes`, `attachments`, `sync_queue` и каталогом кэша изображений `~/.local/share/u-notes/images/`.
- `src/SyncEngine.h/.cpp` — поиск/создание папки `"U-notes"` в корне Drive, последовательная обработка `sync_queue` (`UPLOAD_IMAGE` → `UPSERT_NOTE` → `TRASH_IMAGE` → `TRASH_NOTE`), пагинация `listFiles`, LWW-разрешение конфликтов (`resolveConflict`), догрузка недостающих изображений, `QTimer` автосинхронизации (по умолчанию 5 мин) и debounce `1500 ms` при локальных правках.
- `src/NotesModel.h/.cpp` — `QAbstractListModel` для `GridView` (строка 0 — `"ADD NOTE"`, далее активные заметки).
- `src/BackendFacade.h/.cpp` — QML-синглтон (`QML_ELEMENT`, `QML_SINGLETON`, `UNotesPrivate.BackendFacade`), объединяющий `auth`, `sync`, `notesModel` и `Q_INVOKABLE` методы CRUD заметок и изображений.

### Тесты и сборка (`tests/`, `build/`)
- `tests/tst_localdatabase.cpp` — CRUD заметок/вложений и `sync_queue` в SQLite.
- `tests/tst_authparser.cpp` — PKCE S256 (RFC 7636 vector), парсинг `client_secret.json`, разбор HTTP callback.
- `tests/tst_syncengine.cpp` — сериализация JSON заметок, `resolveConflict` (LWW) и полный `syncNow()` через `MockDriveClient`.
- `build/` — уже настроенная сборка (`cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/home/uventus/.local`), все 4 теста (`appstreamtest`, `tst_localdatabase`, `tst_authparser`, `tst_syncengine`) проходят (`ctest --test-dir build --output-on-failure`).

---

## 2. Что уже полностью готово и проверено

- **UI (Kirigami 2 + PlasmaComponents3, Wayland-native):**
  - Шапка `"U-NOTES"` с кнопкой аккаунта справа и постоянным вертикальным скроллбаром.
  - Адаптивная сетка `GridView` с постоянной карточкой `"ADD NOTE"` и карточками заметок.
  - Плавный оверлей-редактор `NoteEditor.qml` с палитрой цветов, заголовком, `TextArea`, кнопками `Back`, `Cancel`, `Delete`, `Save`.
- **Локальное хранение и персистентность:**
  - Создание, редактирование, удаление и раскраска заметок сохраняются в `QtQuick.LocalStorage` (`NotesStorage.js`) и сохраняются между перезапусками `plasmoidviewer`.
  - Исправлен баг QML с передачей `QVariantList` через сигнал (`Array.isArray` возвращал `false` — заменено на `toStringArray(...)`).
- **Прикрепление изображений локально:**
  - Кнопка `insert-image` в `NoteEditor.qml` открывает `FileDialog` (мультивыбор).
  - Картинки копируются через `org.kde.kquickimageeditor.ImageDocument.saveAs` в каталог `OfflineStorage/Databases` (рядом с базой `LocalStorage`, с запасным fallback в `GenericDataLocation`), поэтому превью не пропадают даже при удалении оригинала.
  - В редакторе отображается горизонтальная лента превью с удалением по крестику (`×`), на карточках в сетке отображается миниатюра первой картинки.
- **Команда проверки, которой пользовался пользователь в `fish`:**
  ```fish
  plasmoidviewer -a /home/uventus/.local/share/plasma/plasmoids/U-Notes/package -f planar -l desktop -s 640x520
  ```

---

## 3. План действий для следующего агента (Этап 3: Google Drive, OAuth 2.0 и C++ плагин)

### Шаг 1. Сборка и установка C++ QML-плагина в систему пользователя
`unotesplugin` (`org.kde.unotes.private`) нужно установить, чтобы `plasmashell` и `plasmoidviewer` видели модуль:
1. Выполнить установку (`cmake --install build` ставит плагин в `/home/uventus/.local/lib/qml/org/kde/unotes/private` и KPackage в `/home/uventus/.local/share/plasma/plasmoids/org.kde.plasma.unotes`):
   ```fish
   cmake --build build
   cmake --install build
   ```
2. Настроить `QML_IMPORT_PATH` для пользовательской сессии Plasma 6 Wayland (и для запуска из `fish`), например через `~/.config/environment.d/u-notes.conf`:
   ```ini
   QML_IMPORT_PATH=${HOME}/.local/lib/qml:${HOME}/.local/lib64/qml
   ```
   (Либо установка с `-DCMAKE_INSTALL_PREFIX=/usr` и `sudo cmake --install` без настройки `environment.d`.)
   Для быстрого теста без перезапуска `plasmashell`:
   ```fish
   env QML_IMPORT_PATH=/home/uventus/.local/lib/qml plasmoidviewer -a /home/uventus/.local/share/plasma/plasmoids/U-Notes/package -f planar -l desktop -s 640x520
   ```

### Шаг 2. Переключение QML UI с `NotesStorage.js` на `UNotesPrivate.BackendFacade`
1. В `package/contents/ui/main.qml`:
   - Импортировать `org.kde.unotes.private as UNotesPrivate`.
   - Заменить `localNotesModel` на `UNotesPrivate.BackendFacade.notesModel`.
   - Привязать `isAuthenticated: UNotesPrivate.BackendFacade.auth.isAuthenticated` и `userEmail: UNotesPrivate.BackendFacade.auth.userEmail`.
   - В `NoteEditor` подключить `onSaved` к `BackendFacade.createNote(...)` / `BackendFacade.updateNote(...)` + `attachImageToNote` / `removeImageFromNote`, а `onDeleted` — к `BackendFacade.deleteNote(noteId)`.
   - Важно по UX картинок в `NoteEditor.qml`: при работе через `BackendFacade` проверь `NoteEditor.qml` — для существующей заметки `images` в модели содержит объекты вида `{ id, noteId, driveFileId, fileName, mimeType, localPath, sortOrder, trashed }` (см. `NoteAttachment::toVariantMap()` в `src/NoteTypes.h`), тогда как сейчас в локальной версии `attachedImages` хранит массив строк-URL. Нужно привести `NoteEditor.qml` к единому формату (или передавать/принимать объекты вложений и в `BackendFacade::createNote` / `updateNote` корректно синхронизировать добавленные/удалённые картинки).
   - **Одноразовая миграция локальных заметок из `LocalStorage`:** при первом подключении C++ бэкенда стоит прочитать старые заметки из `NotesStorage.loadNotes()` (если в `LocalDatabase` пусто и миграция ещё не отмечена), перенести их в `LocalDatabase` через `BackendFacade.createNote(...)` и пометить миграцию завершённой, чтобы не потерять заметки, которые пользователь уже создал на Этапе 2!
2. В `package/contents/ui/NotesGridView.qml`:
   - Добавить кнопку ручного обновления `view-refresh` и `BusyIndicator` по `BackendFacade.sync.isSyncing`, а также `Kirigami.InlineMessage` для ошибок `auth.errorMessage` / `sync.lastError`.
   - При клике по карточке передавать `BackendFacade.getNote(model.noteId)` (или объект с `id`, `title`, `content`, `color`, `images`).
3. В `package/contents/ui/AccountDialog.qml` и `package/contents/ui/ConfigGeneral.qml`:
   - Подключить к `UNotesPrivate.BackendFacade.auth` и `UNotesPrivate.BackendFacade.sync`: импорт `client_secret_*.json` (`importCredentialsFile`), поля `Client ID` / `Client Secret` (`setClientCredentials`), кнопки `Sign in with Google` (`startLogin()`), `Cancel` (`cancelLogin()`), `Sync Now` (`syncNow()`), `Sign Out` (`logoutAndReset()`), настройки интервала автосинка (`syncIntervalMinutes`, `autoSyncEnabled` с `function saveConfig()` в `ConfigGeneral.qml`).

### Шаг 3. Проверка Google Drive OAuth 2.0 и реальной синхронизации
1. Убедиться, что при нажатии **Sign in with Google** открывается системный браузер (Wayland-native, `QDesktopServices::openUrl`), локальный `QTcpServer` принимает `/callback`, токены сохраняются в **KWallet** (`kwalletd6`) и не сбрасываются после перезапуска виджета.
2. Проверить сценарии Google Drive API v3 в реальном аккаунте:
   - Автоматический поиск или создание папки `"U-notes"` в корне Google Drive.
   - Создание/обновление `note_<uuid>.json` и загрузка `.png`/`.jpg` файлов через `multipart/related`, корректное заполнение `driveFileId` в `images` внутри JSON.
   - Скачивание заметок и изображений с Drive на «чистую» локальную базу.
   - Мягкое удаление (`trashed: true`) заметки и её картинок на Drive.
   - Оффлайн-редактирование и доотправка очереди `sync_queue` при возврате сети.
3. Не нарушать Wayland-native ограничения (никаких X11-костылей и ручного позиционирования окон).
