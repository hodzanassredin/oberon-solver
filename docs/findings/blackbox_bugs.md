# Ошибки BlackBox, найденные верификатором, — есть во всех версиях

Четыре ошибки ниже есть во всех проверенных версиях BlackBox:

- в снимке DIA261123 (ветка `fixes` active_bb);
- в официальном репозитории `bbcb/bbcp` (ветка `blackbox20`);
- в сборке BB64LIN261221;
- в active_bb.

Каждая подтверждена настоящим запуском в BlackBox (драйверы в `tests/cp_real/confirm/`, запуск —
`scripts/cp_confirm.sh`). Подробности — в [active_bb.md](active_bb.md), находки 5–8.

## 1. Проверка длины, которая сама переполняется (3 ошибки)

Процедуре передают буфер `x`, начало `beg` и длину `len`. Перед работой с памятью она проверяет, что
кусок помещается в буфер: `beg + len <= LEN(x)` (или `LEN(x) >= beg + len`).

Если `len` очень большое, сумма `beg + len` переполняет `INTEGER` и становится отрицательной. Проверка
проходит, хотя кусок выходит за буфер. Дальше идёт работа с памятью в обход проверок BlackBox
(`SYSTEM.MOVE`, `SYSTEM.ADR`, вызов функции на C), и память молча портится.

| № | Где | Что происходит |
|---|---|---|
| 5 | `CommV24.SendBytes`/`ReceiveBytes` (последовательный порт; Lin, Fbsd, Nbsd, Obsd, Win) | отправка и приём за пределами массива; отрицательный `beg` тоже не проверяется |
| 6 | `Files.ReadBytes`/`WriteBytes`, `Files64` (Lin, Fbsd и др.) | `SYSTEM.MOVE` затирает стек, процесс падает |
| 8 | `CommTCP.ReadBytes`/`WriteBytes` (Lin, Fbsd, Nbsd, Obsd, Win) | `recv` пишет в память за массивом; на сокете затёрто 49 байт |

Исправление: проверять без сложения — `len <= LEN(x) - beg`, и отдельно `beg >= 0`, `len >= 0`
(коды трапов прежние).

## 2. Особый случай `MIN(LONGINT)` (1 ошибка)

| № | Где | Что происходит |
|---|---|---|
| 7 | `IntToString` в `Kernel` (`BInt`/`LInt`), `Files` и модулях `Gui` всех платформ | для отрицательного числа берётся `-x`, но `-MIN(LONGINT)` не помещается в `LONGINT` и остаётся отрицательным; дальше выход за границу массива (TRAP 135) при печати числа |

Исправление: обработать `MIN(LONGINT)` отдельно (например, печатать последнюю цифру до смены знака).

## Где в исходниках BlackBox

Пути — от корня BlackBox: `<подсистема>/Mod/<файл>`. Номера строк — по снимку DIA261123 (ветка `fixes`
active_bb, `.cp`). В официальном `bbcb/bbcp` (`blackbox20`) и в BB64LIN261221 те же модули лежат в `.odc`
по тем же путям. «Запуском» — подтверждено драйвером на Linux; остальное — та же строка в копии для другой
платформы (найдено поиском, не запускалось).

### №5 — подсистема `Comm`, модуль `CommV24`, `SendBytes` и `ReceiveBytes`

| Файл | Строки | Платформа |
|---|---|---|
| `Comm/Mod/V24__Lin.cp` | 182, 215 | Linux — запуском (`ConfV24`) |
| `Comm/Mod/V24__Fbsd.cp` | 182, 215 | FreeBSD |
| `Comm/Mod/V24__Nbsd.cp` | 182, 215 | NetBSD |
| `Comm/Mod/V24__Obsd.cp` | 182, 215 | OpenBSD |
| `Comm/Mod/V24__Win.cp` | 135, 179 | Windows |

### №8 — подсистема `Comm`, модуль `CommTCP`, `Stream.WriteBytes` и `Stream.ReadBytes`

| Файл | Строки | Платформа |
|---|---|---|
| `Comm/Mod/TCP__Lin.cp` | 377, 398 | Linux — запуском (`ConfTCP`) |
| `Comm/Mod/TCP__Fbsd.cp` | 383, 402 | FreeBSD |
| `Comm/Mod/TCP__Nbsd.cp` | 386, 405 | NetBSD |
| `Comm/Mod/TCP__Obsd.cp` | 386, 405 | OpenBSD |
| `Comm/Mod/TCP__Win.cp` | 295, 313 | Windows |

### №6 — модули `Files`/`Files64` платформенных подсистем, `Reader.ReadBytes` и `Writer.WriteBytes`

| Файл | Модуль | Строки | Платформа |
|---|---|---|---|
| `Lin/Mod64/Files.cp` | `LinFiles` (amd64) | 851, 938 | Linux — запуском (`ConfFiles`) |
| `Lin/Mod/Files.cp` | `LinFiles` | 853, 938 | Linux |
| `Lin/Mod/Files64.cp` | `LinFiles64` | 787, 872 | Linux |
| `Fbsd/Mod/Files.cp` | `FbsdFiles` | 837, 922 | FreeBSD |
| `Nbsd/Mod/Files.cp`, `Nbsd/Mod/Files64.cp` | `NbsdFiles`, `NbsdFiles64` | 835, 920; 758, 843 | NetBSD |
| `Obsd/Mod/Files.cp`, `Obsd/Mod/Files64.cp` | `ObsdFiles`, `ObsdFiles64` | 834, 919; 758, 843 | OpenBSD |
| `Win/Mod/Files.cp`, `Win/Mod/Files64.cp` | `WinFiles`, `WinFiles64` | 777, 862; 707, 792 | Windows |
| `Ole/Mod/Data.cp`, `Ole/Mod/Storage.cp` | `OleData`, `OleStorage` | 403, 455; 209, 261 | Windows (та же проверка `beg + len <= LEN(x)`) |

### №7 — `IF x < 0 THEN x := -x` при печати `LONGINT`

| Файл | Модуль, процедура | Строка |
|---|---|---|
| `System/Mod64/Kernel.cp` | `Kernel.BInt`, `Kernel.LInt` (amd64) | 695, 896 |
| `System/Mod/Kernel.cp` | `Kernel.ErrLog.Int` | 617 |
| `Lin/Mod64/Kernel.cp`, `Lin/Mod/Kernel.cp` | `LinKernel` | 106; 103 |
| `Fbsd/Mod/Kernel.cp`, `Nbsd/Mod/Kernel.cp`, `Obsd/Mod/Kernel.cp`, `Win/Mod/Kernel.cp` | платформенные ядра | 102, 101, 101, 117 |
| `Lin/Mod/Gui.cp` | `LinGui.IntToString` | 61 — запуском (`ConfInt`, копия процедуры) |
| `Fbsd/Mod/Gui.cp`, `Nbsd/Mod/Gui.cp`, `Obsd/Mod/Gui.cp` | `*Gui.IntToString` | 85 |
| `Lin/Mod64/Files.cp`, `Lin/Mod64/Files64.cp` | `LinFiles.IntToString`, `LinFiles64.IntToString` | 182; 176 |
| `Lin/Mod/Files.cp`, `Lin/Mod/Files64.cp` | то же | 185; 176 |
| `Fbsd/Mod/Files.cp`, `Nbsd/Mod/Files.cp`, `Nbsd/Mod/Files64.cp`, `Obsd/Mod/Files.cp`, `Obsd/Mod/Files64.cp` | `*Files.IntToString` | 180, 180, 174, 180, 174 |
| `Win/Mod/Files.cp`, `Win/Mod/Files64.cp` | `WinFiles.IntToString`, `WinFiles64.IntToString` | 197; 174 |
| `Check/Mod/Log.cp` | `CheckLog.IntToString` | 31 |

## Как нашли

Верификатор выдал FAIL «переполнение INTEGER» в проверке длины (№5, 8) и в `-x` (№7); подозрения
подтверждены запуском. №6 найдена по образцу №5 (модуль `Files` верификатор тогда разобрать не мог) и тоже
подтверждена запуском.
