# U-Notes (KDE Plasma 6 / Wayland)

Современный виджет заметок для рабочего стола и панели KDE Plasma 6 с нативной поддержкой Wayland и синхронизацией через официальный **Google Drive REST API v3**.

## Возможности
- Нативный UI на **Kirigami 2** и **PlasmaComponents3** (без устаревших компонентов Plasma 5).
- Адаптивная сетка заметок с постоянной карточкой `ADD NOTE` и видимым вертикальным скроллбаром.
- Авторизация **OAuth 2.0 + PKCE** через системный браузер и локальный `QTcpServer` (`http://127.0.0.1:<port>/callback`).
- Хранение токенов в **KWallet**, настроек — в **KConfig**, локального кэша и оффлайн-очереди — в **SQLite**.
- Поддержка нескольких изображений (`.png`, `.jpg`, `.webp`) на заметку, выбор цвета карточки, встроенный редактор (`StackView`) и отдельное Wayland-окно редактора.
- Синхронизация в папку `U-notes` в корне Google Drive (лёгкие `.json` файлы заметок + файлы изображений по `driveFileId`), разрешение конфликтов Last-Write-Wins, мягкое удаление (`trashed: true`).

## Сборка и тестирование

```bash
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
ctest --test-dir build --output-on-failure
```

## Установка

### Вариант 1: Локально для текущего пользователя (`~/.local`)
```bash
cmake --install build
mkdir -p ~/.config/environment.d
cat <<'EOF' > ~/.config/environment.d/u-notes.conf
QML_IMPORT_PATH=${HOME}/.local/lib64/qml:${HOME}/.local/lib/qml
EOF
```
После этого перезапустите `plasmashell` (или перелогиньтесь в Wayland-сессию):
```bash
systemctl --user restart plasma-plasmashell.service
```

### Вариант 2: Системно (`/usr`)
```bash
cmake -B build-sys -G Ninja -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-sys
sudo cmake --install build-sys
systemctl --user restart plasma-plasmashell.service
```

## Настройка Google Drive OAuth 2.0
1. Откройте [Google Cloud Console](https://console.cloud.google.com/), создайте проект и включите **Google Drive API**.
2. В разделе **APIs & Services → Credentials** создайте **OAuth 2.0 Client ID** с типом **Desktop app**.
3. Скачайте файл `client_secret_*.json` (или скопируйте `Client ID` и `Client Secret`).
4. Нажмите на иконку аккаунта в правом верхнем углу виджета **U-Notes**, импортируйте JSON-файл и нажмите **Войти через Google**.
