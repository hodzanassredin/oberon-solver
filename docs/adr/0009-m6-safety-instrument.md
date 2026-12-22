# 0009. M6: --safety, подтверждение OBNC, слои аннотаций, инструментирование

Статус: принято (веха M6 закрыта, кроме переписи корпуса OJB/Texts). Дата: 22.12.2026.

## Задача

Закрыть M6 (ADR 0008, «Что осталось»):

1. `verify --annotations PATH` — слои аннотаций в VC.
2. `verify --safety` в CP: порт `safety.py` и режима безопасности `verifier.py`
   (встраивание вызовов с бюджетом, развёртка циклов, Houdini, `wrap32`/переполнение,
   слияние путей), флаги `--unroll`, `--no-confirm`, `--assume-terminated-strings`,
   `--keep-going`, `--show-proved`.
3. Подтверждение контрпримеров через OBNC: драйвер, сборка, запуск, классы
   CONFIRMED / NOT REPRODUCED / DRIVER FAILED.
4. Инструментирование (`instrument.py`) и его команда.
5. Эталоны: вердикты Python в режиме безопасности; вывод инструментирования байт в байт.

Приёмка: вердикты и классы подтверждения совпадают с Python; CP нигде не даёт PROVED
там, где Python его не даёт.

## Решение

1. **Слои (`--annotations`).** `ObvCli.LoadLayer` (M3, `check`) теперь вызывается и в
   `verify`, и в `verify --safety` между разбором и анализом; файл или каталог, порядок
   как в Python. Вердикты на `tests/sema/UseFiles.obn` + слой совпадают с Python.
2. **`ObvVc.VerifySafety`.** Тот же `Verifier`, режим задают глобальные флаги
   (`gSafety`, `gHoudini`, `gUnroll`, `gAssumeTerm`, `gKeepGoing`) — как поля
   `Verifier(safety=True)` в Python:
   - обязательства «assert-then-assume» с видом (`Obligation.kind`, сопоставление
     метки → вид как `_classify`), перемаркировка на месте вызова
     «label in P (line N)» с исходной позицией (`originLine/Col`);
   - вызовы встраиваются (`InlineCall`: глубина 8, бюджет 1000 инструкций, вызываемое
     ≤ 300), иначе `AbstractCall` (havoc изменяемого, `requires` как обязательство);
     вложенные процедуры отдельно не проверяются;
   - циклы: `unroll` итераций целиком, затем абстракция (селекторы
     `NewAbstraction`) с инвариантами Houdini (кандидаты `LoopCandidates` и
     `ObvPure.RankingCandidates`, шаги ≤ 6, глубина 2, 25 с, `QuickValid` ≤ 2 с);
   - `JoinBranches`/`MergeStates` — слияние путей IF/CASE/REPEAT через `ite` с
     компактными термами; `SafetyArith` — деление на ноль, `MIN DIV -1`, отрицательный
     делитель; LSL — `wrap32`; длины открытых массивов 1..INT_MAX;
   - `InferReturnFacts` — «result # NIL» для функций-указателей (отдельный прогон без
     Houdini, факт принят только при unsat всех его обязательств).
   `--keep-going`: процедура с ошибкой VC попадает в `Result.skipped`, остальные
   проверяются (строки `SKIPPED` в отчёте).
3. **Решение и отчёт.** `ObvCli.SolveReport` переиспользуется; найденный только через
   абстракцию контрпример даёт UNKNOWN-кандидата с причиной
   «counterexample found only through an over-approximation (…); it may be spurious»
   (`_solve_with_abstractions`, описания абстракций отсортированы). `ObvSafety`:
   `CollectFindings` (группа = строка, колонка, вид, метка; FAIL > UNKNOWN-кандидат >
   UNKNOWN), `Report` — текст `print_safety_report` байт в байт.
4. **Контрпримеры.** `ConcreteCex`: запрос с `(get-value …)` через новый
   `Solver.RunText*`, ограничение длин массивов 8, 64, без; элементы — до 4096;
   значения разбираются `ObvSexp`. Печать входов — как `_format_value`.
5. **OBNC.** `ObvSafety.Confirmer`: временный каталог (`mktemp -d`), исходник с
   `export_everything` (звёздочки по позициям из `ParseInterface`), драйвер
   `generate_driver`, сборка `CFLAGS=-ftrapv obnc`, запуск `timeout 10`. Процессы —
   `/bin/sh -c` через `ObvProc`, вывод в файлы каталога, код выхода — через маркер в
   stdout (сигнал = 128 + n, как `returncode < 0` в Python; `exec` в `sh -c`, чтобы
   оболочка не дописывала «Aborted (core dumped)»). Классификация — как в Python,
   включая «driver trapped elsewhere» и правило «строка RETURN + 1».
6. **Инструментирование.** См. раздел ниже.

### Инструментирование

`ObvInstrument` — порт `instrument.py`/`instrument_cli.py`: `ObvInstrument.Run IN OUT`,
`bin/obv instrument FILE [-o OUT]`.
Модуль разбирается и анализируется (`ObvSema.Analyze`, без заглушек), затем меняется
на месте. Python делает то же на `deepcopy`: в нём уже есть изменения семантики, а сама
семантика копию больше не читает, поэтому результат совпадает.
Исключений нет: первая ошибка — `ObvTypes.err`, после каждого шага проверяется `Ok()`.
Строка ошибки — `ObvErrors.Format`, как в остальных эталонах.
Ключи операндов old (`_expr_key`) — канонические строки в `ObvMap`; `repr` узлов в
сообщениях («cannot translate expression NilLit(pos=Pos(...))») воспроизведён по полям
dataclass.
Сохранены особенности Python: аннотации циклов (`decreases`) при перестройке
WHILE/REPEAT теряются; анонимные массивы под old выносятся в `rtArrN` перед
записью-владельцем или в конец TYPE; счётчик имён свой у каждой процедуры.
Эталоны: `scripts/golden.py --instrument` → `tests/golden/instrument/` (примеры и
`tests/instrument`), 56/56 байт в байт; тест `test_instrument_matches_python_goldens`.
Отличия: TypeError Python (`_expr_key`/`_flatten_old` на Deref и пр.) в CP — строка
ошибки; нечитаемый файл — «error: cannot read file».

## Эталоны

`scripts/golden.py --safety` → `tests/golden/safety/<key>.json` для `tests/safety/*`:
`S.obn`, `T.obn` (исходники `test_safety.py`), `ObncStrings.obn` (OBNC, MPL-2.0,
заголовок сохранён), `OberoncStrings.Mod` (oberonc, MIT, заголовок сохранён). Запуск
`--safety --show-proved` с подтверждением OBNC; находка = процедура, строка, колонка,
метка, статус, класс подтверждения. Конкретные значения входов не сравниваются: текст
SMT в режиме безопасности у CP не обязан совпадать байт в байт, и z3 может выбрать
другую модель (на `ObncStrings` два входа отличаются, классы те же). Правило
`unknown-or-failed` (ADR 0004) действует. Тест `test_safety_matches_python_goldens`.

Итог: 4/4 случая (22 + 4 + 111 + 279 находок; 24, 4, 123, 279 проверок) — вердикты и
классы совпадают; полный текст отчёта на `S` и `T` совпадает с Python байт в байт.

## Отступления

- Houdini без кандидатов объектных инвариантов и ghost-владельцев; `PointerWalks` без
  концов Reach по объектным инвариантам. На эталонах не проявляется; в худшую сторону
  (меньше доказанного), не в PROVED.
- Решение последовательное (Python может решать параллельно) — на вердикты не влияет.
- Драйвер не восстанавливает объекты кучи: вход-указатель не NIL → контрпримера нет
  (DRIVER FAILED «no concrete counterexample»); восстановление кучи из модели, как в
  Python, не перенесено. На эталонах не проявляется.
- `--keep-going` без «мягкого» семантического анализа: ошибка анализа останавливает
  весь модуль (Python пропускает процедуру).
- OJB + слой `corpus_layer/OJB.ann` не в эталонах: прогон Python идёт дольше 10 минут;
  перепись корпуса (`scripts/corpus_safety.py`, «82.1%») в CP не повторена.

## Что осталось (M7)

- FOL/SmtFol/SpecFol, ядро и оракул доказательств, proof engine и агент, `--certify`,
  кэш лемм JSON, `--bitvec`.
- Из M6: перепись корпуса в CP (OJB, Texts, Stars), куча в драйверах, мягкий анализ
  для `--keep-going`, кандидаты Houdini для объектных инвариантов.

## Источники

- `oberon_verifier/safety.py`, `oberon_verifier/verifier.py` (режим `safety`,
  `inline_call`, `houdini_contract`, `join_branches`, `infer_return_facts`),
  `oberon_verifier/instrument.py`, `oberon_verifier/cli.py`.
- `bb/Obv/Mod/Vc.cp`, `Safety.cp`, `Instrument.cp`, `Cli.cp`, `Smt.cp`;
  `scripts/golden.py`; `tests/test_bb.py`; `tests/safety/`, `tests/golden/safety/`.
