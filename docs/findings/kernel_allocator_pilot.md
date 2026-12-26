# Пилот: распределитель кучи ядра BlackBox под контрактами

Вопрос: нашёл бы верификатор ошибку ядра «sliver» (`Kernel.NewBlock` ASSERT 22, docs/findings/bb_kernel_sliver.md),
если требования распределителя записать контрактами, и доказал бы он исправление? Ответ: да, на срезе
распределителя. Без контрактов (как в прогонах active_bb) — нет: `NewBlock` целиком пропускался (`SYSTEM.VAL` к
указателю на запись не поддерживался), а встраивание вызовов не дало бы нужных фактов о блоках.

## Что проверяется

- `tests/cp_real/kernel/KernelAlloc.cp`: срез `System/Mod64/Kernel.cp` active_bb на `2c49a208^` (до исправления) плюс
  `LinKernel.AllocateClusterMem` (`Lin/Mod64/Kernel.cp`). Процедуры `NewBlock`, `MakeFreeMulticluster`,
  `AllocateCluster`, `GetOldFreeBlock`, `Insert`, `FirstBucket`, `MarkBucket`, `UnmarkBucket`, `Erase` — без изменений,
  кроме перечисленного в шапке файла: убраны строки `IF debug`; `monoClusterMem` — константа `FALSE` (Linux,
  многокластерная куча), поэтому `MakeFreeMonocluster` — заглушка; в `AllocateCluster` метод платформы стал вызовом
  локальной копии `AllocateClusterMem`, убраны `ASSERT(platform.initialized)` и диагностика цепочки кластеров; сборщик
  (`FastCollect`, `Collect`) и `IndexInsert` — пустые заглушки; `TypeDesc`, `Reducer` сокращены.
- `tests/cp_real/kernel/KernelAllocFix.cp`: то же на `2c49a208` (строка `IF a = 16 THEN INC(tsize, 16); a := 0 END`).
- `tests/cp_real/kernel/KernelAlloc.ann`: требования (слой аннотаций, код не тронут).
- `tests/cp_real/kernel/stubs/LinLibc.def`: `mmap` — `MAP_FAILED` или адрес, кратный 4096 (POSIX).

Запуск (≈ 10 с; тело `GetOldFreeBlock` по бюджету `SKIPPED`):

```
bin/obv verify tests/cp_real/kernel/KernelAlloc.cp --stubs tests/cp_real/kernel/stubs \
    --annotations tests/cp_real/kernel/KernelAlloc.ann --safety --keep-going --query-budget 40
```

Без `--query-budget` — ≈ 3,5 мин на версию: тело `GetOldFreeBlock` проверяется (и не доказывается, см. ниже).

## Контракты

Размеры: `tsize` — полный размер блока (кратен 16, не меньше 32); у свободного блока поле `size` = полный размер − 8,
то есть `size MOD 16 = 8`. `NewBlock` делит блок: остаток `a = b.size + 8 - tsize` — 0 или ≥ 32 (`ASSERT 22`
— само требование потребителя, его писать не надо, оно уже в коде).

| Процедура | Контракт | Источник |
|---|---|---|
| `AllocateCluster` | `c = NIL` или `c.size = size`, или `size < 262144` и `c.size = 262144` | `LinKernel.AllocateClusterMem`: `MAX(size, clusterSize)`, при неудаче mmap — ровно `size` |
| `MakeFreeMulticluster` | `tsize ≥ 32`, кратен 16 ⇒ `fb = NIL` или `fb.size + 8 = tsize`, или `tsize + 24 < 262144` и `fb.size + 8 = 262112` | блок нового кластера `(c.size - 24) DIV 16 * 16 - 8` |
| `GetOldFreeBlock` | `size ≥ 32`, кратен 16 ⇒ `fb = NIL` или `fb.size MOD 16 = 8` и (`fb.size + 8 = size` или остаток ≥ 32) | комментарий в коде: бакеты с остатком 16 пропускаются |
| `Insert` | `blk # NIL`, `size ≥ 32` | заголовок `FreeDesc` 24 байта |
| `MarkBucket`, `UnmarkBucket`, `FirstBucket` | номер бакета `0 .. N-1` (`FirstBucket`: до `N`) | |
| `NewBlock`, `AllocateCluster`, `MakeFreeMulticluster` | `allocated`, `allocCount`, `used` в `0 .. 2^50` | счётчики байт меньше адресного пространства |

Все производители блоков (`GetOldFreeBlock`, `MakeFreeMulticluster`) помечены `calls: contract`: `NewBlock`
проверяется по их контрактам, а их тела — отдельно против контрактов.

## Что нашёл верификатор

До исправления (`KernelAlloc.cp`):

```
  NewBlock
    FAIL    tests/cp_real/kernel/KernelAlloc.cp:275:4  ASSERT may fail
       input: size = 262073; …
```

`size = 262073` ⇒ `tsize = (262073 + 23) DIV 16 * 16 = 262096`; `GetOldFreeBlock` вернул `NIL`, `MakeFreeMulticluster`
дал блок нового кластера 262144 байт: `fb.size + 8 = 262112`, остаток `262112 - 262096 = 16`. Это ровно
воспроизведённый трап (`ConfSliver`: `NEW(p, 262050)`, `size = 28 + n`). Других контрпримеров нет: при `tsize < 262096`
остаток ≥ 32, при `tsize + 24 ≥ 262144` кластер ровно по запросу, остаток 0.

После исправления (`KernelAllocFix.cp`): ASSERT 22 доказан. Доказаны также постусловие `MakeFreeMulticluster` (из
контракта `AllocateCluster`) и постусловие `AllocateCluster` (из кода `AllocateCluster` и `LinKernel.AllocateClusterMem`
с контрактом `mmap`), предусловия `Insert`, переполнения в арифметике размеров и адресов `NewBlock`.

Почему люди ошиблись: требование «остаток 0 или ≥ 32» было записано один раз — в `ASSERT 22` потребителя — и
исполнено только одним производителем (`GetOldFreeBlock` обходит бакет с остатком 16). Второй производитель,
`MakeFreeMulticluster`, обещал лишь «блок не меньше `tsize`» (комментарий «make a new free block of at least tsize
bytes»), а размер его блока зависит от `clusterSize` платформы. На 32-битном ядре заголовок свободного блока 16 байт,
и любой остаток > 0 годился — шаблон был верен; при переходе на 64 бита минимум стал 32, а контракт производителя
никто не пересмотрел. С контрактами у каждой процедуры это расхождение — обычный FAIL в месте вызова.

## Изменения верификатора

ADR 0012 п. 57:

- `SYSTEM.VAL(P, a)` для `P = POINTER TO RECORD`: объект `P` по адресу `a` (поля — карты кучи `P`);
  `SYSTEM.VAL(LONGINT, p)` — адрес (`< 2^47`).
- Псевдонимы: запись в поле «сырой» записи (из `SYSTEM.VAL`) забывает карты других записей, запись в обычную — карты
  сырых. Объекты одной записи по разным адресам раньше считались непересекающимися (допущение «типизированной
  памяти»); теперь нет: запись в поле сырого объекта сохраняет только объекты по непересекающимся адресам, а
  непересечение заявляется `DISJOINT(p, q)` / `Formal.Disjoint` (обязательство вызывающего; `examples/cp/SysValRec.cp`:
  `AssumedDisjoint` больше не доказан, `GoodDisjointArith` доказан арифметикой адресов). Эффект на пилот: ASSERT 22 по-прежнему
  FAIL до исправления и доказан после; в `MakeFreeMulticluster` постусловие и два переполнения (строки 237/238) стали
  UNKNOWN — после `c.next := new` (c — кластер списка) верификатор не знает, что `new` не перекрывает `c`. Добавить
  `DISJOINT` в слой здесь некуда: нужен инвариант «кластеры списка `root` не пересекаются» (ацикличность + непересечение,
  инвариант цикла), которого слой пока не выражает. Разбор (TASK.md, открытая задача 18, 2026-12-26): достаточно
  `c < new` и выравнивания обоих на 4096 (тогда `c + 24 <= new`); выравнивание `new` следует из контракта `mmap`,
  но выравнивание узла `c` после `c := c.next` — свойство всех узлов списка, нужен инвариант объектов кучи (открытая
  задача 16); инвариант цикла по одной переменной `c` его не даёт.
  После слияния с контрактами процедурных типов (те же рамки, другой текст запросов) ещё и постусловие
  `AllocateCluster` (строка 16 слоя) стало UNKNOWN по бюджету (`canceled`): запрос тот же по смыслу и выполним
  (z3 даёт unsat при rlimit ×15 с seed 1 и 2, при seed 0 — нет), это неустойчивость эвристик z3 на нелинейной
  арифметике `(base + 15) DIV 16 * 16` вместе с кванторами рамки сырой записи, а не потеря факта.
- Слой `calls: contract`: вызов по контракту вместо встраивания (`examples/cp/CallsContract.cp`).
- Контрпример при входах-указателях ищется сначала с `NIL` (иначе «could not extract concrete values»).

## Инвариант объекта кластера (pack/unpack, TASK.md 16, 2026-12-26)

`tests/cp_real/kernel/KernelAllocPack.cp` — копия `KernelAllocFix.cp`: в `MakeFreeMulticluster` записи `next`
окружены `Formal.Unpack(x^)`/`Formal.Pack(x^)` (под `IF Formal.check`, код не меняется). Слой
`KernelAllocPack.ann` — `KernelAlloc.ann` плюс

```
(*@ packed object invariant Cluster: (SYSTEM.VAL(LONGINT, self) MOD 4096 = 0) & ((self.next = NIL) OR PACKED(self.next)) *)
```

(выравнивание кластера и «следующий тоже упакован» — так свойство переходит по списку), `AllocateCluster` обещает
выравнивание результата, `MakeFreeMulticluster`/`NewBlock` требуют `(root = NIL) OR PACKED(root)`. Houdini
предлагает для `c` кандидат `PACKED(c)`; инвариант объекта даёт `c MOD 4096 = 0`, вместе с `c < new` — `DISJOINT`.
Результат (`--safety --query-budget 80`, ~45 с, эталон `tests/golden/cp/KernelAllocPack.ann.safety.txt`):

| | доказано | FAIL | UNKNOWN |
|---|---|---|---|
| `KernelAllocFix` (бюджет 40) | 74 | 3 | 4 |
| `KernelAllocPack` | 101 | 5 | 1 |

- Постусловие `MakeFreeMulticluster` и оба переполнения строки 250 доказаны; `Pack(c^)`, `Pack(new^)` и
  непересечение записи `FreeDesc.size` в `MakeFree` с упакованными кластерами — тоже.
- Остался UNKNOWN завершения обхода (нужна ацикличность — её инвариант объекта не даёт: «следующий упакован»
  выполняется и на цикле).
- Новые FAIL — цена модели: записи в другие сырые записи (`Insert`: `FreeDesc.size`; `Erase`: данные `IntArr`)
  обязаны не пересекаться с упакованными кластерами, а что свободный блок лежит внутри кластера, но не на его
  заголовке, — это инвариант кучи сборщика (см. ниже). Это настоящий пробел в рассуждении, а не ложная тревога модели.
- Для решателя понадобилось брать цепочки рамок сырых записей (факты `(forall ((rb Int)) …` и монотонность closed)
  транзитивно (`ObvVc.IsChainFact` в `RelevantFacts`, только при packed-инвариантах в модуле): иначе после второй
  записи в окне значение поля терялось из среза фактов.

## Пределы

- Тело `GetOldFreeBlock` не доказано (без бюджета: постусловие FAIL, `ASSERT 34` FAIL, разыменования `NIL`
  FAIL, завершение циклов UNKNOWN). Нужны инварианты кучи: в списке `free[i]` только блоки класса `i` с
  `size MOD 16 = 8`, списки ацикличны и кончаются `sentinel`, бит `nonEmpty` ⇔ `free[i] # sentinel`. Их пришлось бы
  выразить объектными/модульными инвариантами (`Reach`, `FORALL` по бакетам) и доказывать в `Insert`, `Sweep`,
  `GetOldFreeBlock`, `LastBlock` — то есть в сборщике.
- Завершение обхода цепочки кластеров в `MakeFreeMulticluster` — UNKNOWN (нужна ацикличность `root`). Постусловие и
  переполнения строки 237/238 доказываются с инвариантом объекта кластера (`KernelAllocPack.cp`, раздел выше).
- `Erase` (`POINTER TO ARRAY [untagged] OF INTEGER`) — FAIL по индексам: у `[untagged]`-массива нет длины, верификатор
  её не знает; нужен контракт «`adr .. adr + 4*words` внутри блока».
- `MakeFreeMonocluster` (Windows, монокластерная куча: `platform.Commit`, `LastBlock`, редукторы) вне среза; там
  тот же шаблон без проверки остатка — его стоит проверить тем же способом.
- `S.ADDRESS` в модели — 32-битный `INTEGER` (`ObvVc.ResolveTypeName`), поэтому в контракте `mmap` есть граница
  адреса `< 2^30`; на ход доказательства о размерах она не влияет.
- Сборщик заменён пустыми заглушками: вывод о `NewBlock` от него не зависит только потому, что контракт
  `GetOldFreeBlock` не зависит от состояния кучи.

## Что нужно для всего ядра

1. Инварианты кучи как модульные инварианты слоя (классы бакетов, `size MOD 16 = 8`, ацикличность и непересечение
   списков и кластеров) — и доказательство их сохранения в `Insert`, `Sweep`, `GetOldFreeBlock`, `LastBlock`.
2. Модель памяти без допущения «типизированной памяти» там, где ядро переинтерпретирует память (блок → `FreeBlock`
   → объект с тегом): разделение по диапазонам адресов (`[a, a + SIZE)`) вместо карт по типам.
3. Контракты платформы (`Platform.AllocateClusterMem`, `Commit`) на методах абстрактной записи, а не через копию
   `LinKernel` (у вызова метода сейчас нет контракта — только хавок).
4. 64-битный `S.ADDRESS` в модели.
5. Код-процедуры (`[code]`), `SYSTEM.GET/PUT` по адресам блоков, обход стека и регистров в сборщике — вне модели;
   для них — только контракты-заглушки.

Пока проверка ограничена срезом и слоем; ядро BlackBox (active_bb) не менялось.
