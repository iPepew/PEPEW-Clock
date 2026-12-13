# PEPEW Clock

**ESP32-S3 Smart Clock & PepePow Miner with signed OTA updates**  
**Умные часы и майнер PepePow на ESP32-S3 с подписанными OTA-обновлениями**

[English](#english) · [Русский](#русский) · [Отдельная русская версия](README_RU.md)

[Latest release / Последний релиз](https://github.com/iPepew/PEPEW-Clock/releases/latest) · [Stable OTA](ota/stable.json) · [All releases / Все релизы](https://github.com/iPepew/PEPEW-Clock/releases) · [Community / Сообщество](https://pepepow.net/)

<p align="center">
  <img src="docs/images/display-v1.6.1.webp" alt="PEPEW Clock physical TFT display running firmware v1.6.1" width="360">
</p>

*Real device photograph — firmware v1.6.1 shown as an example. Check the latest release and Stable OTA above.*  
*Фотография реального устройства — версия v1.6.1 приведена как пример интерфейса. Актуальную версию смотрите в разделе релизов и Stable OTA.*

---

## English

### About the project

**PEPEW Clock** is an open-source, community-developed smart clock and PepePow (PEPEW) miner for the ESP32-S3. It combines a desktop digital clock, real mining over Stratum, market-price display, USB diagnostics and signed over-the-air firmware updates.

The project is intended for learning, experimentation and participation in the PepePow network on microcontrollers, rather than competing with dedicated high-performance mining hardware.

### Features

- v1.6.6: automatic dual-core HooHash with single-core fallback, cached BLAKE3, adaptive Stratum, branded LAN login, live diagnostics, JSON export and voluntary Global Network. See [release notes and validation limits](docs/RELEASE_V166.md).

- Digital clock, Wi-Fi status, firmware version and color graphics on an optional ILI9341 TFT.
- HooHash V110 mining through compatible Stratum pools; presets for Edison Lab, Bowserlab and Zpool, plus a custom endpoint.
- Estimated pool hashrate in MH/s derived from accepted-share difficulty, with accepted/rejected counters. Physical hash computation rate in H/s is available separately through USB diagnostics. The estimate is not a direct reading from the pool API or the CPU's physical speed.
- PEPEW market-price display, with Edison Light API as primary source and CoinPaprika as fallback.
- Community artwork: PEPEW Miner mascot and animated PepewPick.
- Wi-Fi configuration portal; support for TFT and headless ESP32-S3 profiles.
- Signed Wi-Fi OTA updates, verified firmware integrity, two application partitions, software recovery safeguards and automated build/security checks.

### Firmware and updates

**Always check the current release rather than the version visible in the example photo.**

| Resource | Purpose |
| --- | --- |
| [Latest GitHub release](https://github.com/iPepew/PEPEW-Clock/releases/latest) | Latest published non-prerelease and download assets |
| [Stable OTA manifest](ota/stable.json) | Authoritative firmware version offered to compatible devices via OTA (`version` and `enabled` fields) |
| [All releases](https://github.com/iPepew/PEPEW-Clock/releases) | Release history and experimental builds |
| [Changelog](CHANGELOG.md) | Development history |
| [GitHub Actions](https://github.com/iPepew/PEPEW-Clock/actions) | Build, tests and security checks |

The source on `main`, release listings and active OTA manifest may differ during development. Existing OTA-compatible devices periodically check the signed stable manifest and can install a newer compatible version without a USB connection. Keep the device powered during an update.

### Hardware and first installation

| Component | Configuration |
| --- | --- |
| MCU | ESP32-S3 N16R8 |
| Flash / PSRAM | 16 MB / 8 MB (OPI) |
| Optional display | ILI9341 TFT, 2.8 inch, 320 × 240, SPI |
| Network | 2.4 GHz Wi-Fi |
| USB diagnostics | 115200 baud |

1. Read the [hardware wiring guide](docs/HARDWARE.md) and [backup instructions](docs/BACKUP_RU.md). Verify your exact board and display before connecting power.
2. Select the desired stable release and use its matching source and build instructions. Open `PEPEWMiner/PEPEWMiner.ino` in Arduino IDE; keep the accompanying files together.
3. Use ESP32S3 Dev Module, 16 MB flash, OPI PSRAM, USB CDC On Boot and the supplied [custom OTA partition layout](PEPEWMiner/partitions.csv). The [build workflow](.github/workflows/auto-ota-stable.yml) records the verified toolchain and library versions.
4. Back up existing flash/NVS before changing partitions. Compile and flash the initial installation over USB. An OTA application binary is not a complete factory flash image.
5. Configure Wi-Fi, payout address, worker and pool through the device's setup portal; use USB diagnostics to verify mining and accepted shares. For setup details, follow the notes for the selected release.

### Documentation and community

- [Hardware](docs/HARDWARE.md) · [Flash backup](docs/BACKUP_RU.md) · [OTA automation](docs/OTA_AUTOMATION_RU.md)
- [Hashrate accounting](docs/HASHRATE_FORMULA_RU.md) · [Security policy](SECURITY.md) · [Security hardening](docs/SECURITY_HARDENING_RU.md)
- [Artwork library](assets/README.md) · [PEPEW Miner](assets/pepew-miner/) · [PepewPick](assets/pepewpick/) · [Circular Miner](assets/pepew-circular-miner/)
- [Issues and feedback](https://github.com/iPepew/PEPEW-Clock/issues) · [PEPEW website](https://pepepow.net/) · [Telegram community](https://t.me/pepepow_ru)

### Security and licensing

OTA uses ECDSA P-256 manifest signatures, SHA-256 integrity checks and TLS certificate verification. Updates are tested before publication. This does not imply hardware Secure Boot, flash encryption or guaranteed bootloader rollback; security properties depend on the installed firmware and hardware. Stratum may be unencrypted. Never publish private signing keys, Wi-Fi passwords or device flash dumps.

Firmware is licensed under [GPL-3.0](LICENSE), with original third-party notices preserved; see [licenses](licenses/) and the license of each artwork pack. Vulnerability reporting instructions are in [SECURITY.md](SECURITY.md).


---

## Русский

### О проекте

**PEPEW Clock** — открытый проект сообщества PepePow (PEPEW): умные настольные часы и майнер на базе ESP32-S3. Устройство объединяет цифровые часы, реальный майнинг через Stratum, отображение стоимости монеты, USB-диагностику и подписанные обновления прошивки по Wi-Fi.

Проект предназначен для изучения майнинга на микроконтроллерах, экспериментов и участия в сети PepePow, а не для конкуренции с высокопроизводительным майнинговым оборудованием.

### Возможности

- Цифровые часы, индикатор Wi-Fi, номер прошивки и цветная графика на опциональном TFT-дисплее ILI9341.
- Майнинг HooHash V110 через совместимые Stratum-пулы: предустановки Edison Lab, Bowserlab и Zpool, а также произвольный адрес пула.
- Расчётный пуловый хешрейт в MH/s на основании сложности принятых шар, счётчики Accepted/Rejected. Физическая скорость вычислений в H/s доступна отдельно через USB-диагностику. Расчётный показатель не является прямым ответом API пула или физическим хешрейтом процессора.
- Отображение рыночной стоимости PEPEW: основной источник Edison Light API, резервный — CoinPaprika.
- Фирменные изображения сообщества: логотип PEPEW Miner и анимированная кирка PepewPick.
- Веб-интерфейс первоначальной настройки Wi-Fi, поддержка плат с TFT-дисплеем и без дисплея (HEADLESS).
- Подписанные обновления по Wi-Fi, проверка целостности прошивки, два OTA-раздела, программные меры восстановления, автоматическая сборка и проверки безопасности.

### Прошивки и обновления

**Актуальную версию всегда смотрите в разделе релизов и в манифесте Stable OTA. Номер прошивки на фотографии приведён исключительно для примера.**

| Раздел | Назначение |
| --- | --- |
| [Последний релиз](https://github.com/iPepew/PEPEW-Clock/releases/latest) | Последний опубликованный обычный релиз и файлы для скачивания |
| [Stable OTA](ota/stable.json) | Действующая версия, доступная совместимым устройствам по OTA (поля `version` и `enabled`) |
| [Все релизы](https://github.com/iPepew/PEPEW-Clock/releases) | История версий и экспериментальные сборки |
| [История изменений](CHANGELOG.md) | Развитие проекта |
| [GitHub Actions](https://github.com/iPepew/PEPEW-Clock/actions) | Сборка, тесты и проверки безопасности |

Исходный код в `main`, список опубликованных релизов и действующий OTA-манифест могут различаться в процессе разработки. Совместимые устройства с настроенным OTA периодически проверяют подписанный стабильный манифест и могут самостоятельно устанавливать более новую прошивку без подключения USB. Во время обновления не отключайте питание.

### Оборудование и первоначальная установка

| Компонент | Конфигурация |
| --- | --- |
| Микроконтроллер | ESP32-S3 N16R8 |
| Flash / PSRAM | 16 МБ / 8 МБ (OPI) |
| Опциональный дисплей | ILI9341 TFT, 2,8″, 320 × 240, SPI |
| Сеть | Wi-Fi 2,4 ГГц |
| USB-диагностика | 115200 бод |

1. Ознакомьтесь со [схемой подключения](docs/HARDWARE.md) и [резервным копированием](docs/BACKUP_RU.md). Перед подачей питания проверьте характеристики конкретной платы и дисплея.
2. Выберите стабильный релиз и соответствующие ему исходники. Откройте `PEPEWMiner/PEPEWMiner.ino` в Arduino IDE, сохраняя все сопутствующие файлы в папке.
3. Выберите ESP32S3 Dev Module, Flash 16 MB, OPI PSRAM, USB CDC On Boot и [пользовательскую схему OTA-разделов](PEPEWMiner/partitions.csv). Проверенные версии ядра и библиотек указаны в [сценарии сборки](.github/workflows/auto-ota-stable.yml).
4. Перед изменением разметки сохраните резервную копию Flash/NVS. Скомпилируйте и установите первую прошивку через USB. OTA-файл приложения не является полным образом заводской прошивки.
5. Настройте Wi-Fi, адрес кошелька, имя воркера и пул через портал устройства. Проверьте майнинг и приём шар по USB-диагностике. Подробности настройки смотрите в описании выбранного релиза.

### Документация и сообщество

- [Подключение оборудования](docs/HARDWARE.md) · [Резервная копия](docs/BACKUP_RU.md) · [Автоматизация OTA](docs/OTA_AUTOMATION_RU.md)
- [Методика расчёта хешрейта](docs/HASHRATE_FORMULA_RU.md) · [Политика безопасности](SECURITY.md) · [Усиление безопасности](docs/SECURITY_HARDENING_RU.md)
- [Графические ресурсы](assets/README.md) · [PEPEW Miner](assets/pepew-miner/) · [PepewPick](assets/pepewpick/) · [Circular Miner](assets/pepew-circular-miner/)
- [Вопросы и предложения](https://github.com/iPepew/PEPEW-Clock/issues) · [Сайт PEPEW](https://pepepow.net/) · [Telegram сообщества](https://t.me/pepepow_ru)

### Безопасность и лицензия

OTA использует подпись манифеста ECDSA P-256, контроль целостности SHA-256 и проверку TLS-сертификатов. Перед публикацией выполняются автоматические тесты. Это не означает наличие аппаратного Secure Boot, шифрования Flash или гарантированного отката загрузчиком: конкретные свойства защиты зависят от установленной прошивки и оборудования. Stratum может работать без шифрования. Не публикуйте закрытые ключи, пароли Wi-Fi и дампы Flash.

Прошивка распространяется по [GPL-3.0](LICENSE) с сохранением уведомлений сторонних компонентов; см. [лицензии](licenses/) и условия каждого набора графических ресурсов. Порядок сообщения об уязвимостях описан в [SECURITY.md](SECURITY.md).


## Global Network / Глобальная статистика

![PEPEW Global Network daily snapshot](https://raw.githubusercontent.com/iPepew/PEPEW-Clock/network-stats/stats/network-stats.svg)

[Daily aggregate JSON](https://github.com/iPepew/PEPEW-Clock/blob/network-stats/stats/network-stats.json) · [Daily history](https://github.com/iPepew/PEPEW-Clock/blob/network-stats/stats/history.json)

Edison PPLNS tagged participants only; sampled once daily from public pool data, not a worldwide census or physical ESP32 speed. Starting with v1.7.1, registration is automatic for new and upgraded Edison devices and is part of the Edison worker naming protocol, with no separate off switch. The pool sees a persistent random worker identifier in place of the configured worker name; the public GitHub aggregate contains no wallet addresses or device identifiers. No additional device telemetry. Failed or stale pool reads leave the previous timestamped sample unchanged. GitHub image caching may delay display.

Только зарегистрированные устройства Edison PPLNS; один снимок в сутки, а не число всех устройств мира или физическая скорость ESP32. Начиная с 1.7.1 регистрация новых и обновлённых устройств Edison автоматическая и является частью протокола именования воркера; отдельного переключателя отключения нет. Пул получает постоянный случайный идентификатор вместо заданного имени воркера. На GitHub публикуются только агрегаты без адресов кошельков и идентификаторов. Дополнительных запросов от часов нет. При недоступности API сохраняется предыдущий снимок с датой. Кэш GitHub может задерживать отображение.
