# 0008. M5, завершение: --pure, ступени решателя, SET/REAL/строки, заглушки импорта

Статус: принято (веха M5 закрыта). Дата: 22.12.2026.

## Задача

Закрыть M5 (ADR 0007, раздел «Что осталось»):

1. `verify --pure` в CP: выбор `decreases` по вердиктам z3 (`pure.verify_pure`),
   обязательство «loop termination» (UNKNOWN), снимки `old`. Цель — 11 примеров
   `examples/pure` и SMT-эталоны к ним, итого 41/41.
2. Ступени `SolverBackend.check`, перечисленные в ADR 0007 как отступление:
   объектные инварианты (лёгкий запрос, наземные экземпляры, закреплённая модель,
   конечная вселенная) и ограниченный поиск контрпримера Reach.
3. SET, REAL, строки и CHAR в VC; `SYSTEM.VAL` с REAL и SET; `verify --stubs` с
   вызовами и переменными импортированных модулей.

Приёмка: 41/41 примеров; CP нигде не даёт PROVED там, где Python его не даёт.

## Решение

1. **`--pure` (`ObvCli.VerifyPure`).** Повтор `verify_pure`: `RejectAnnotations`,
   затем раунды «разбор → `ObvPure.Purify(choices)` → анализ → `ObvVc.VerifyModule`
   → z3». Семантическая ошибка в строке выбранного цикла сдвигает кандидата
   (`rounds + 1`, полный пересчёт). После решения — `_variant_status` по
   обязательствам «loop variant ...» в позиции цикла (UNKNOWN из-за помощника —
   флаг `Obligation.helperDep` — не считается); сначала отвергаются FAILED, иначе
   UNKNOWN; `redo` — процедуры отвергнутых циклов, сбрасывается в «всё», если среди
   них помощник или не процедура верхнего уровня. Лимит раундов — 12 и не меньше
   числа кандидатов. Снимки `old` уже даёт `Purify` (M3).
   - Отступление: в частичном раунде CP строит VC всего модуля, но решает только
     отчёты процедур из `redo`; прочие отчёты (и вердикты) берутся из прошлого
     раунда. Запросы этих процедур от раунда не зависят (их `decreases` не менялись),
     поэтому итог тот же, что у `verify_module(only=redo)`.
     `ApplyHelperDependencies` — только в полных раундах, как в Python (в частичном
     отчёте Python помощников нет).
   - «loop termination»: `Verifier.AddUnknownObligation` (`forced_unknown`): один раз
     на цикл, без предположений, цель `true`, решатель не вызывается.
   - `--pure --smt` тоже запускает z3 (кандидаты выбираются по вердиктам) и печатает
     запросы итогового раунда. Эталон `scripts/golden.py --smt` для `pure__*`:
     `verify_pure` с закреплённым z3, затем `purify` с итоговыми индексами и печать
     запросов без решателя.
2. **`ObvSmt.Solver.Check` = `SolverBackend.check`.** Порт на `ObvSexp`:
   `InstantiatedObjinv` (`instantiated_objinv_script`, сколемизация отрицаемого
   `forall`, `iu_*`, `objinv_*`), `FiniteUniverse` (`finite_universe_script`,
   `fu_u_*`, `fu_g_*`, `fu_p_*`, листья и `v_ext_*` в порядке сортировки),
   `PinnedQuery` (`build_pinned_query`: скаляры модели, `as-array` → `lambda`),
   `BoundedReachQuery` (`bounded_reach_formulas` с полярностью, `reach_lo/hi`,
   экземпляры аксиом развёртки → `true`, `closed_ll` по определению) и
   `CheckPlain` (`_check_plain`: развёртка помощников, полный запрос, модель через
   `(get-model)` в том же сеансе, при `unknown` и Reach — поиск глубины 6).
   Сроки — как в Python: лёгкий запрос `min(t, 10000)`, экземпляры 5000, закреплённая
   модель и конечная вселенная 3000, квантифицированный запрос после экземпляров
   3000; срок обмена с сеансом — `max(10 с, t + 10 с)` (`_deadline`).
   Причины (`reason`) и модели хранятся в `Solver.output/reason`, в JSON не выводятся.
3. **Абстракции.** `SmtBuilder.NewAbstraction`/`UsedAbstractions`
   (`abstraction_selectors`); в `ObvCli.SolveReport` — `_solve_with_abstractions`:
   FAILED с использованным селектором перепроверяется с `(not sel)`, иначе UNKNOWN.
4. **SET, REAL, строки.** SET — `(_ BitVec 32)`: литералы и диапазоны (константная
   маска + `bvshl`/`bvlshr`), `+ - * /`, унарный минус, `IN`, `ORD`, `INCL/EXCL`
   (как `v := v ± {x}`), обязательство «set element range». REAL — непрозрачные
   значения `<proc>_real`/`<proc>_rcmp`, привязанные к селектору «REAL arithmetic is
   not interpreted»; `FLT`, `FLOOR` (свежее целое), `ABS`, `PACK/UNPK`. Строки —
   `string_value` (массив `str` с фактами символов и 0X), строковые константы и
   односимвольные константы для массивов CHAR, присваивание строки фиксированному
   и открытому массиву («string fits into array»), строковые аргументы, присваивание
   открытого массива («source array fits into destination»).
5. **`SYSTEM.VAL`** с REAL (непрозрачно) и SET (`int2bv`, `set_to_int`, биты REAL —
   `<proc>_realbits` под селектором). Неподдержанное преобразование и неизвестный
   оператор — семантические ошибки, как в Python (раньше — `unsupported`).
6. **Заглушки импорта.** `ExecImportedCall` (`exec_imported_call`): без заглушки —
   селектор «no stub», хавок аргументов-переменных; с заглушкой — проверка
   `requires`, селектор «stub without contract» при пустом контракте, хавок
   импортированных переменных и импортированных полей кучи, свежие VAR-аргументы и
   результат, `ensures` как предположения. Импортированные переменные — во входном
   окружении. `ObvCli.Verify ... --stubs DIR`, `bin/obv verify FILE --stubs DIR`.
7. **Проверки.** `SMT_CASES` += 11 примеров `pure__*` → 41/41 (тексты запросов байт в
   байт, вердикты по `tests/golden/*.json`). `scripts/golden.py` `BB_CASES` и
   `tests/test_bb.py::test_cases_match_python` — живое сравнение CP с Python на
   `tests/bb_cases`: сломанные двойники `text_objects`/`owned_ring` из
   `tests/test_objinv.py`/`tests/test_ownership.py` (наземные экземпляры, закреплённая
   модель, конечная вселенная, Reach глубины 6), `scope_reach` (глобальный инвариант
   с Reach), `set_ops`, `real_ops`, `strings`, `system_val`, `stub_use` (+ `stubs/Lib.def`,
   по мотивам `tests/test_language.py`): одинаковые запросы, одинаковые вердикты, нет
   PROVED у CP без PROVED у Python.

## Рассмотренные варианты

**`only=redo` в `ObvVc.VerifyModule`.** Отвергнуто: потребовало бы протянуть фильтр
через `Variants`/`Strengthening`; полный пересчёт VC дешёв, а решаются только нужные
отчёты.

**Хранить `--pure` эталоны SMT от первого раунда (без z3).** Отвергнуто: запросы
первого раунда не те, по которым получены вердикты; эталон должен описывать итог.

**Ступени решателя в отдельном модуле.** Отвергнуто: им нужны внутренности
`SmtBuilder` (объявления, функции, `reachFacts`); модуль `ObvSmt` остаётся единым.

## Последствия

- 41/41 примеров: одинаковые запросы и вердикты; CP-вердикты на `tests/bb_cases`
  совпадают с Python.
- Отступление ADR 0007 «нет ступеней» снято. Остаются отличия без влияния на вердикт
  PROVED: нет запроса `(get-info :reason-unknown)` и разбора моделей в отчёт; нет
  proof engine (FOL), поэтому UNKNOWN Python, доказанный движком, у CP остаётся
  UNKNOWN (в эталонах таких ячеек нет).

## Не установлено

- Поведение на запросах, где z3 близок к сроку: ступени зависят от времени, как и в
  Python (правило `unknown-or-failed`, ADR 0004).
- `--pure` с `--stubs`/`--check-overflow` проверены только на корпусе примеров.

## Что осталось (M6, M7)

- M6: `--safety` (ObvSafety, `inline_call`, Houdini, `wrap32`), инструментирование
  (ObvInstrument + CLI), подтверждение контрпримеров через OBNC, `verify
  --annotations` (слои аннотаций в VC), перепись корпуса.
- M7: FOL/SmtFol/SpecFol, ядро и оракул доказательств, proof engine и агент,
  `--certify`, запись кэша лемм JSON (порядок ключей как в Python), `--bitvec`.

## Источники

- `oberon_verifier/pure.py` (`verify_pure`, `_variant_status`), `oberon_verifier/smt.py`
  (`SolverBackend.check`, `_check_plain`, `instantiated_objinv_script`,
  `finite_universe_script`, `build_pinned_query`, `bounded_reach_formulas`),
  `oberon_verifier/verifier.py` (`opaque_real`, `eval_set_literal`, `string_value`,
  `exec_string_assignment`, `open_array_assignment`, `convert_system_value`,
  `exec_imported_call`, `_solve_with_abstractions`).
- `bb/Obv/Mod/Cli.cp`, `Smt.cp`, `Vc.cp`, `Pure.cp`; `scripts/golden.py`; `tests/test_bb.py`.
