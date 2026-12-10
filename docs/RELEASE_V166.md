# PEPEW Clock 1.6.6 — Performance & Community Update

## English
- Auto dual-core mining when authorized work, internal heap and PSRAM permit; independent contexts, disjoint nonce parity, per-core counters, cooperative retirement before OTA and resource/health fallback. Single can be persisted by USB or LAN; Dual requests automatic activation. Hardware runtime is not verified.
- HooHash FP64 retained; cached BLAKE3 prefix, optional primary linear coefficient cache enabled only after a same-digest measured boot test. Host reference tests do not establish ESP32 speedup.
- Stratum AUTO pacing starts at 2.5s, lowers toward 1.2s after positive ACKs, backs off to 5s after timeout, two outstanding shares. SAFE and FAST remain available. No unsupported claim that the pool reconnect issue is solved.
- Local branded login replaces browser Digest popup. HMAC-SHA256 proof, one-time challenge, session cookie, peer binding, CSRF, logout. No permanent password is sent; HTTP is not encrypted, active MITM/session interception remains possible. Trusted LAN only. Existing owner credentials and Windows Monitor key unchanged.
- Navigation with hover/focus/active, 10s overview updates, browser-only chart, boot benchmark, manual device JSON, Edison JSON via browser (CORS fallback direct link).
- Optional Global Network on Edison PPLNS: explicit opt-in via setup; random worker ID; one daily pool snapshot via GitHub Actions, aggregate-only JSON/SVG and history. Verified API schema/window on GitHub Actions (900 seconds). Not a worldwide census, daily unique population or physical hashrate. No device requests to GitHub.
- Signed OTA mechanism, graphics, board profile and NVS layout retained. Publication requires exact source CI and protected signing environment.

## Русский
- Два ядра по умолчанию при доступности ресурсов, отдельные контексты/nonce, автоматический Single при нехватке RAM/отсутствии прогресса Core 0, освобождение второго контекста перед OTA. Команды MINER SINGLE/MINER DUAL или кнопки панели; Single сохраняется.
- Кэш BLAKE3 76-байтового заголовка; предварительный расчёт матричных коэффициентов на первом ядре только после проверки совпадения digest и измеренного ускорения. FP64 сохранён.
- AUTO Stratum 1200–5000 мс, старт 2500 мс, уменьшение после положительных ACK, увеличение после тайм-аутов. Два outstanding, SAFE/FAST и очистка устаревшей очереди. Исправление переподключений требует реального теста.
- Фирменный вход, поля admin/пароль, Show, Logout, HMAC-SHA256 и одноразовый challenge; cookie с ограничением времени, CSRF. Пароль не передаётся в открытом виде; HTTP не шифрует сессию и не защищает от активного MITM. Только доверенная LAN.
- Навигация, автообновление 10с, график в браузере, Benchmark, скачивание JSON часов и Edison (при CORS — прямая ссылка).
- Global Network: добровольное участие через Setup, только Edison PPLNS; один ежедневный снимок через GitHub Actions, JSON/SVG и история. Живой API подтвердил окно 900с. Не число всех часов мира и не физическая скорость. Никаких запросов от устройства к GitHub.
- Подписанная OTA, настройки Wi-Fi/кошелька, TFT/HEADLESS, разметка Flash и ключ мониторинга сохраняются.

## Release decision / Решение
Owner explicitly requested immediate Stable OTA with automatic dual and branded authorization. No prior physical hardware/browser test of this release, no verified dual-core throughput, no 48–72 h stability result. This exception is documented under STABLE_RELEASE_APPROVAL.md. CI and signing remain mandatory. Keep a USB recovery path. After update capture BENCHMARK/MATRIX_CACHE/FLOW and the JSON/CSV monitor data. If a board becomes unstable, use MINER SINGLE via USB or panel, and report findings. A same-version re-release is not allowed by the immutable OTA flow.

Владелец явно запросил немедленную публикацию Stable OTA с двумя ядрами и фирменным входом. До выпуска не подтверждены реальные TFT/HEADLESS, браузер, скорость двух ядер и стабильность 48–72 ч. Исключение из предварительной аппаратной проверки задокументировано, CI и подпись обязательны. Сохраните возможность восстановления по USB. После обновления проверяйте Core 0/Core 1, BENCHMARK/MATRIX_CACHE, FLOW и журналы Windows Monitor. При нестабильности — MINER SINGLE. Не считать заявленные улучшения фактически измеренным приростом.
