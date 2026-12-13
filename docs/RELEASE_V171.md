# PEPEW Clock 1.7.1 — Global Network (draft release notes)

## Русский

Global Network включается автоматически для устройств, работающих на Edison PPLNS, после первого запуска или OTA-обновления до 1.7.1. Дополнительное подтверждение и повторная настройка не требуются. Создаётся и сохраняется случайный идентификатор устройства; пул видит его вместо обычного имени воркера (имя настроек и кошелёк сохраняются). GitHub получает данные из публичного API пула и публикует только агрегированные показатели: число активных зарегистрированных устройств, расчётный пуловый хешрейт и распределение версий. Часы не отправляют дополнительных запросов для этой функции. Снимок формируется раз в сутки; другие пулы пока не учитываются.

Регистрация является обязательной частью именования воркера в профиле Edison PPLNS, отдельного переключателя отключения нет. Это изменение распространяется и на устройства, ранее не участвовавшие в Global Network. При выборе другого пула данная регистрация не применяется. Идентификатор не является анонимным относительно пула, который получает обычные данные Stratum, включая кошелёк и имя воркера. Исторический обычный воркер сохраняется в истории пула; новый идентификатор может появиться отдельной строкой.

## English

Global Network registration is automatic for new and upgraded Edison PPLNS devices from 1.7.1 and is a required part of the Edison worker naming protocol. A persistent random worker identifier replaces the configured worker name on the pool; the configured wallet and worker settings remain intact. GitHub publishes aggregate statistics only, sourced from the pool public API once daily. No extra device telemetry requests. There is no separate off switch. Devices that did not participate before are included upon upgrade. Other pool profiles do not use this registration. The pool can still link its normal Stratum wallet and worker data. Other pools are not covered. Hardware and live API validation pending.