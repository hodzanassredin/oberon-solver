# Охота за ошибками BlackBox, декабрь 2026

Проверено дерево active_bb, ветка `main-obx`, коммит `88c079e2`; только чтение. Уже известные находки не
повторяются: [blackbox_bugs.md](blackbox_bugs.md), [bb_kernel_sliver.md](bb_kernel_sliver.md),
`active_bb-fixes/FIXES.md` (А1–А18, Б1–Б12).

Во время охоты в рабочем дереве active_bb появились незакоммиченные правки чужой сессии: исправлен `CryptoOsRandom.Fill`,
правки в `TLS.cp`, `X509.cp`, `AosStreams.cp`. Поэтому драйвер берёт `OsRandom.cp` из коммита `88c079e2`.

Запуск: `ACTIVE_BB=<путь к active_bb> scripts/cp_confirm.sh`. Драйверы лежат в `tests/cp_real/confirm/`.

## Итог

| | Число |
|---|---|
| Подтверждены запуском | 2 (одна — новый класс в Crypto, одна — новый экземпляр известного класса №7) |
| Вероятные, не подтверждены | 3 |
| Отклонены после чтения кода | около 60 мест с шаблоном `a + b <op> LEN(...)` и около 40 мест с `x := -x` |

## Подтверждённые

### 1. `CryptoOsRandom.Fill`: проверка границ переполняется, `read()` пишет за буфер

- Где: `Crypto/Mod/OsRandom.cp:32`, делегат `Crypto/Mod/OsRandom__Lin.cp:26` (`ReadFd`) и `:39` (`fread`).
- Что не так: проверка `(ofs < 0) OR (len < 0) OR (ofs + len > LEN(buf))` пропускает `ofs = 4, len = MAX(INTEGER)`,
  потому что сумма переполняется и становится отрицательной. Делегат Linux вызывает
  `read(fd, ADR(buf[4]), MAX(INTEGER))`, и `/dev/urandom` пишет за 8-байтовый буфер до 32 МиБ за один вызов.
  На следующем витке индекс `buf[ofs + done]` даёт трап, но память к этому моменту уже испорчена.
- Как подтверждено: драйвер `ConfOsRnd`.
  - `Ok` (`len = 4`): `Fill TRUE`, соседнее поле цело.
  - `Hook` (шпион-делегат): `hook reached: ofs=4 len=2147483647 LEN(buf)=8`. Проверка обёртки пропустила длину.
  - `Wrap` (настоящий делегат): `TRAP 135` в `CryptoOsRandom__Lin.ReadFd` после первого `read`. В другом запуске было
    `Recursive trap at the same PC … Aborting immediately`, то есть куча испорчена.
- Исправление: `len > LEN(buf) - ofs`. Именно это внесено в рабочее дерево active_bb, но ещё не закоммичено.

### 2. `SqlDB.LongToString`: `MIN(LONGINT)` (новый экземпляр класса №7)

- Где: `Sql/Mod/DB.cp:249`, вызов из `AddItem` (`DB.cp:311`) для значения `Dialog.Currency` в SQL-операторе.
- Что не так: `x := -x` при `x = MIN(LONGINT)` оставляет число отрицательным. `x DIV 10` застревает на `-1`, и
  `REPEAT` пишет `d[j]` за `ARRAY 24`. Итог: `TRAP 135`.
- Как подтверждено: драйвер `ConfSqlLong`. Процедура скрыта, поэтому в драйвере её дословная копия
  (`DB.cp:245–256`). `Ok` печатает `-123.45`, `Min` даёт `TRAP 135 index out of range` в `LongToString`.
- Исправление: обработать `MIN(LONGINT)` отдельно, как сделано в `Controls.cp:1245` и `Json/Mod/Write.cp:214`.

## Вероятные (не подтверждены запуском)

1. `RaftVLog.Machine.Restore`, `Raft/ModActive/VLog.cp:231` и `:239`. Длина `len` записи снимка читается из входа
   (`Get`, до `2^31-1`). Проверка `p + len > LEN(b^)` переполняется. Дальше идут `NEW(x, len)` почти на 2 ГиБ и
   `S.MOVE` из `b[p]` за конец снимка. Порчи кучи нет (пишется в новый `x`), но вместо `good := FALSE` получается
   падение по доступу к памяти или по нехватке памяти на повреждённом или чужом снимке (InstallSnapshot).
   Не запускалось: тянет `RaftVNode`, `ActorVGrain`. Исправление: `len > LEN(b^) - p`.
2. `WebQpack.Enc.FieldB`, `Web/ModActive/Qpack.cp:759`. Метод экспортирован. Не проверяются `nb + nl <= LEN(n)`,
   `vb + vl <= LEN(v)` и знак `nl`, `vl`, а сумма `e.fbLen + nl + vl` может переполниться. `S.MOVE` читает за `n` и `v`.
   Единственный вызов (`H3.cp:753`) передаёт корректные диапазоны, так что ошибка латентная, для внешних клиентов API.
3. `CheckLog.IntToString`, `Check/Mod/Log.cp:31`, и `Gl3d/ModWin/Win.cp:49` `IntStr` (`MIN(INTEGER)`). Тот же класс
   №7. В первом случае индекс выходит за `Buffer`, во втором печатается один `-` без трапа. Модули
   вспомогательные, низкий приоритет.

## Отклонённые классы

- Сумма `a + b` в проверке, когда индекс начала проверяется самим языком (`ADR(buf[beg])`, `buf[ofs + i]`).
  Переполнение даёт трап, а не порчу памяти. Сюда входят `KvLin.Store.Read/Write`, `Kv/ModActive/Fault.cp`,
  `PSS.ToFixed`, `AosStreams.SetRaw`, `Os.WriteAllFd`.
- Длины из сетевых форматов ограничены форматом (`2^24` в TLS и H2), поэтому переполнения нет: `TLS.cp` (12 мест),
  `H2.cp`, `Hpack`, `Transport`.
- Последующая проверка отсекает огромное значение: `PSS` verify (`sigLen > k`), `PKCS1` (`srcLen > k - 11`),
  `WsClient` (`maxMsg` в `ParseHeaderX`).
- `x := -x` с отдельной веткой для `MIN`: `Strings.IntToString`, `Controls.cp`, `Json/Mod/Write.cp`. Вещественные
  числа (`Web/Mod/Json.cp`) не в счёт. Kernel, Files и Gui уже учтены в находке №7.
- `SHORT(LEN(str^))` в `SqlOdbc*` (`SQLDescribeColW`): имя столбца длиннее 32767 нереально.
- Отрицательная длина при чтении документа (`StdLinks` `NEW(v.cmd, len)`, `StdRasters` `beg + len`): трап на
  повреждённом документе, обычное для BlackBox поведение.
- Данные прогона (`active_bb_fails.tsv`): провалы в `Lin/*Files*`, `Console`, `Inflate`, `Sql/DB` разобраны выборочно.
  Кроме `LongToString`, это предусловия по соглашению (`FullName`, внутренние индексы таблиц) или уже известные
  находки (`IntToString`, `ReadBytes`).
