# Контроль целостности вычислительного ядра HooHash

SHA-256 файлов из рабочего исходника v1.2 и кандидата v1.4.4 RC1:

- `pow.c`: `e2b94063bb70d858bab2f92d95490a4e49111ad894bf09c2ae5a3896a8ed327f` (совпадает с v1.2)
- `pow.h`: `ed5d04fc2d3f7cd90fbc86ea13f489225fdb503cddef8451f8896f286bf91fbe` (совпадает с v1.2)
- `blake3.c`: `aa8c1a48f80f28399bc050231f5cf7c36bffb77541efa16ee8bfca43d06821e6` (совпадает с v1.2)
- `blake3.h`: `c6afa4a206a7edfcd9bcbdbc9432d28c5cca53601ea2d1df9822377a6d74630b` (совпадает с v1.2)
- `blake3_impl.h`: `b5d342096211d5d253ef2e6e03c1494b2ebe880af94f195e3ba6a339585166b4` (совпадает с v1.2)
- `blake3_dispatch.c`: `d1d334ddfeaf8dd32e703d5171e425a2b2926538b5878a3c6da0dc9ee8eba970` (совпадает с v1.2)
- `blake3_portable.c`: `2bc25b0dad67b4329d0b49cfa075ab2b0d04e424addbddc4e9c389c52a192524` (совпадает с v1.2)
- `check.h`: `ff70f6f886aabd501a2a9a6d7d0d3cf102fc7bee425223300fa08f370186d953` (совпадает с v1.2)

Изменён только управляющий код Arduino. Проверка цепочки `chainCheck()` выполнена на машине с GCC, что не заменяет аппаратные и сетевые испытания.