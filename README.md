# ESP32 Keychain

Карманный IoT-брелок на ESP32-S3 с цветным экраном, анимированным ASCII-букетом и ретро-игрой **Signal Shift**. Расцветку букета можно менять с телефона по локальной Wi-Fi-сети. В игре телефон становится контроллером для одного из двух игроков.

**Цель проекта** — практиковаться в сборке и программировании встраиваемого IoT-устройства и сделать брелок в подарок близкому человеку.

## Как выглядит

### Экран ESP32

| Летний ASCII-букет | Signal Shift | Меню подключения |
| :---: | :---: | :---: |
| <img src="docs/screenshots/bouquet.gif" alt="Анимация летнего ASCII-букета на экране ESP32" width="240"> | <img src="docs/screenshots/signal-shift.png" alt="Игровое поле Signal Shift на экране ESP32" width="240"> | <img src="docs/screenshots/wifi.png" alt="Меню подключения по Wi-Fi на экране ESP32" width="240"> |

<details>
<summary>Ещё две расцветки букета</summary>

| Лавандовая | Янтарная |
| :---: | :---: |
| <img src="docs/screenshots/bouquet-lavender.png" alt="Лавандовый ASCII-букет" width="240"> | <img src="docs/screenshots/bouquet-amber.png" alt="Янтарный ASCII-букет" width="240"> |

</details>

Кадры экрана ESP32 сняты в предпросмотре прошивки на Mac.

### Экран телефона

| Главное меню | Контроллер игрока |
| :---: | :---: |
| <img src="docs/screenshots/menu.png" alt="Меню расцветок и выбор контроллера на телефоне" width="200"> | <img src="docs/screenshots/controller.png" alt="Кнопки управления игрой на телефоне" width="200"> |

## Железо

- Seeed Studio XIAO ESP32S3 Plus.
- Цветной IPS-экран ST7789, 1,3″, 240×240, SPI.
- Аккумулятор Li‑Po 802035, 3,7 В, 500 мА·ч.

## Как запустить

### На Mac

1. Установи Xcode Command Line Tools, если их ещё нет (`xcode-select --install`).
2. Из корня репозитория запусти `sh preview/run.sh --spi-delay firmware/Lily/Lily.ino`.
3. Открой [localhost:8080](http://localhost:8080). Чтобы подключить телефон из той же Wi-Fi-сети, нажми **B** и открой адрес из окна предпросмотра.

### На плате XIAO

1. Подключи XIAO по USB. В Arduino IDE установи пакет **esp32** и библиотеку **Adafruit ST7735 and ST7789 Library** с зависимостями.
2. Открой [Lily.ino](firmware/Lily/Lily.ino), выбери **XIAO ESP32S3 Plus** и её USB-порт. Загрузи скетч.
3. Нажми **BOOT**. Подключи телефон к сети с экрана брелока и открой показанный адрес.

## Промпт для запуска через агента

Скопируй промпт в свой агент с доступом к терминалу.

```text
Запусти предпросмотр https://github.com/lusm554/esp32-keychain на моём компьютере.
Используй существующую копию репозитория или скачай её через git clone.
Из корня репозитория выполни команду для моей системы:
- macOS — sh preview/run.sh --spi-delay firmware/Lily/Lily.ino (Xcode Command Line Tools).
- Windows — py -3 preview/run_browser.py (Python 3 и MSVC C++17 из Developer PowerShell).
- Linux — python3 preview/run_browser.py (Python 3 и g++ с C++17).
Проверь, что http://localhost:8080/ отвечает. На Windows и Linux открой http://localhost:8080/preview.
Оставь предпросмотр запущенным. Если запуск заблокирован, назови причину.
```
