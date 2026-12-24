# Ошибка распределителя кучи BB64LIN: `Kernel.NewBlock` ASSERT 22 («sliver»)

Не ошибка верификатора и не `active_bb`: ядро BlackBox (`System/Mod/Kernel.odc` мира BB64LIN261221,
установка не менялась). Верификатор на `Crypto_devTLS` падал этим трапом в зависимости от порядка выделений
(ADR 0012, «Пробелы»).

## Причина

`NewBlock(size)` берёт свободный блок `b` и делит его: остаток `a := b.size + 8 - tsize` должен быть `0` или `>= 32`
(`ASSERT((a = 0) OR (a >= 32), 22)` — остаток 16 байт не вмещает заголовок свободного блока, «sliver»).
`GetOldFreeBlock` такие блоки обходит (`b.size - s = 16` пропускается), но блок, только что созданный
`GrowHeap`, не проверяется:

- `MakeFreeMulticluster`: новый кластер `LinKernel.AllocateClusterMem` — `MAX(size, clusterSize)`, `clusterSize =
  262144`; его блок — `(c.size - 24) DIV 16 * 16 - 8`. При `tsize = 262096` остаток ровно 16 — трап.
- `MakeFreeMonocluster` (рост закоммиченной части, слияние с `LastBlock`) — тот же размер без проверки.

Любой запрос, для которого свежий блок оказывается больше ровно на 16 байт, трапит; какой это запрос, зависит
от состояния кучи (отсюда «плавающий» трап на больших прогонах).

## Воспроизведение

`tests/cp_real/confirm/ConfSliver.cp` (в `scripts/cp_confirm.sh`), свежий процесс `blackboxInt`:

```
ConfSliver.Ok       NEW(p, 262018) — allocated, LEN = 262018
ConfSliver.Sliver   NEW(p, 262050) — TRAP 22 (precondition violated) в Kernel.NewBlock ← Kernel.NewArr
```

(`size = 28 + n`, `tsize = (size + 23) DIV 16 * 16 = 262096` при `n = 262045 .. 262060`.)

## Исправление (для авторов BlackBox)

В `NewBlock` после `GrowHeap`: если остаток 16, взять блок на 16 больше (`tsize := tsize + 16` — весь блок
отдаётся без остатка) — или в `MakeFree*` создавать блок, не дающий осколка (`AllocateCluster(tsize + 24 + 32)`).
Верификатор обходит её для своих строк и буферов (`ObvStr.SafeLen`, `ObvBuf.Reserve`: длину, дающую `tsize = 262096`,
увеличивает на 32 байта) — так проходит `Crypto_dev/Mod/TLS.cp` (в прогоне 7 падал в `ObvStr.Builder.Done` ←
`ObvStr.Sub`). Прочие выделения такого размера (записи, списки) не защищены.

## Исправлено в active_bb

Правка в `NewBlock` перед ASSERT: `IF a = 16 THEN INC(tsize, 16); a := 0 END` (блок отдаётся целиком).

- ветка `fixes`: `cf0d5b32` (`System/Mod64/Kernel.cp` + пример `DemoFixHeapSliver`), запись А14 в `FIXES.md` — `b6199da6`;
- ветка `main-obx`: `2c49a208` (`System/Mod64/Kernel.cp`, `System/Mod64Active/Kernel.cp`).

Проверено прогоном (8 × `NEW(p, 262050)` в свежем процессе): до правки трап 22, после — `ok` (std и active).
32-битные ядра не затронуты: заголовок свободного блока 16 байт, любой остаток > 0 вставляется.
Обход в верификаторе (`ObvStr.SafeLen`, `ObvBuf.Reserve`) остаётся, пока используется мир BB64LIN261221.

## Верификатор

На срезе распределителя с требованиями-контрактами верификатор находит ошибку (FAIL, `size = 262073`) и доказывает
исправление 2c49a208 — docs/findings/kernel_allocator_pilot.md (ADR 0012 п. 57).
