# 0006. M5, этапы 0 и 2: порядок полей, помощники и многоступенчатая проверка в CP

Статус: принято (частично выполненная веха M5). Дата: 22.12.2026.

## Задача

Продолжение вехи M5 (ADR 0005, «Что осталось в M5», пункты 1 и 2).

- Этап 0: в ADR 0005 отмечено, что `NameLarge` и `ZeroFacts` обходят поля записи
  в порядке слотов `ObvMap`, а Python — в порядке вставки `dict` (порядок объявления
  полей). Имена констант и порядок фактов могут разойтись с Python.
- Этап 2: помощники и спецификационные функции (`eval_spec_function`,
  `eval_derived_loop`, `define-fun-rec`), обязательство `helper_equivalence`,
  пост-проход `_apply_helper_dependencies`, повтор с `unfold_once` и
  последовательность `SolverBackend.check`. Целевые примеры: `binary_search_spec`,
  `rattle/adler32`, `adler32_bad`, `adler32_block_bad`, `huffman`, `huffman_bad`,
  `inflate`, `inflate_bad`.

## Решение

1. **Порядок полей (этап 0).** `NameLarge` (запись) и `ZeroFacts` (запись) обходят
   `AllFields` типа записи, то есть поля в порядке объявления, с базовыми первыми, как
   `RecordVal.fields` в Python. Других обходов полей по слотам `ObvMap` в `ObvVc` нет.
2. **`ObvSmt`.** `SmtBuilder.funs`: список `FunDef` (имя, формальные параметры, сорта,
   сорт результата, тело) в порядке вставки, как `fun_definitions`. `SetFun` сохраняет
   место уже записанного имени (резерв с пустым телом, затем тело).
   `UsedFunctions` — `used_functions` (обход в глубину по словам, зависимости первыми).
   `Query` печатает `(define-fun-rec ...)` после `declare-const`.
   `UnfoldOnceQuery` — `build_unfold_once_query`: `NIL` без функций или при
   `(forall|exists|let|lambda`; функции объявлены `declare-fun`, на каждое различное
   применение одна развёртка `(let ...)`; аргументы делит `SplitArgs`
   (`_split_top_level`).
3. **`Solver.Check`** повторяет `SolverBackend.check` → `_check_plain` для запросов без
   `:qid objinv` и без `reach_ll`: сначала запрос с одной развёрткой с лимитом
   `min(timeout, 2000)` (только `unsat` что-то значит — доказано), затем полный запрос
   (`unsat` — доказано, `sat` — опровергнуто, иначе неизвестно). Ступени объектных
   инвариантов (лёгкий запрос, наземные экземпляры, закреплённая модель, конечная
   вселенная) и ограниченный поиск Reach в CP не нужны, пока нет кучи: такие запросы
   генератор ещё не строит. Они переносятся вместе с кучей (этап 3).
   `_solve_with_abstractions` тоже не нужен: селекторов абстракций (REAL, `--safety`) в
   CP нет.
4. **`ObvVc`.** `EvalSpecFunction` — `eval_spec_function`: аргументы вычисляются в
   текущем контексте (обязательства границ в аргументах сохраняются), тело — в
   окружении только из формальных параметров, `spec`, без обязательств, с константами
   модуля; стек вызовов запрещает рекурсию; помощник попадает в `helpersUsed`. Без тела
   (помощник с одним `WHILE`) — `EvalDerivedLoop` (`eval_derived_loop`):
   `h_F_loop` с параметрами `h_F_p_x` (массив — ещё `_len`) и переменными цикла
   `h_F_v_i`, тело `(ite cond (h_F_loop params updates) result)`. Вызов — параметры
   цикла и начальные значения переменных.
   `CheckPostconditions` добавляет обязательство «code agrees with explicit definition»
   (`helper_equivalence`, собранное `ObvSema`).
5. **Пост-проход.** `ApplyHelperDependencies` (`_apply_helper_dependencies`) после
   решателя: помощник «плохой», если у собственных отчётов процедуры (не тела модуля)
   есть недоказанное обязательство. Доказанные обязательства отчётов, использовавших
   плохой помощник, становятся `unknown`, транзитивно. `Report` получил `procName` и
   `helpersUsed`. `ObvCli.VerifySource` вызывает его до подсчёта кода выхода.
   Заметки и предупреждения о помощниках (`report.notes/warnings`) в JSON не входят и
   не перенесены.
6. **Эталоны.** Восемь целевых примеров добавлены в `SMT_CASES`: текст запросов
   совпадает байт в байт (в эталоне печатается `build_query`, многоступенчатость его
   не меняет), вердикты совпадают с эталонами `tests/golden/*.json`.

## Proof engine

Python отдаёт обязательство с квантором proof engine (FOL, ядро, агент) до прямого
запроса z3, а `unknown` без кванторов — после. CP идёт только прямым путём, поэтому
там, где доказательство даёт лишь proof engine, CP ответит UNKNOWN, но не PROVED. На
восьми целевых примерах таких ячеек нет: все обязательства, доказанные в эталоне
Python (включая кванторные `IsSorted`, `AllLess`, `BinarySearchStep` в
`binary_search_spec`), доказывает и прямой z3. Единственная нестрогая ячейка —
`inflate_bad`, `Inflate` 229:18 «precondition #1 of CopyBack» (`unknown-or-failed`,
ADR 0004): CP отвечает `unknown`.

## Рассмотренные варианты

**Перенести сразу все ступени `SolverBackend.check`.** Отвергнуто на этом этапе:
ступени объектных инвариантов и Reach разбирают S-выражения и зависят от `$tag`,
`objinv` и аксиом Reach, которых нет до кучи; без генератора их нечем проверить.

**`ObvMap` для `fun_definitions`.** Отвергнуто: порядок `define-fun-rec` в запросе
задаёт порядок вставки, а `ObvMap` его не хранит.

**SET, REAL, строки.** Целевым примерам они не нужны (проверено: после снятия запрета
на помощников ни один из восьми не упирается в `unsupported`); остаются для этапов,
где они встретятся (`system_memory`, `text_objects`).

## Следствия

- CP совпадает с Python (текст и вердикты) на 24 из 41 примера (16 + 8); сверки «только
  по вердикту» не понадобилось.
- Остаются: 5 примеров кучи (`dynamic_dispatch`, `list_reach`, `owned_ring`,
  `piece_ring`, `text_objects`), `system_memory` (SYSTEM), 11 примеров `--pure`.
- Тесты: `bin/obv test` — 37 пройдено (новый `Obv_devVc.TestFunDefs`);
  `scripts/golden.py --smt --check` — 24 `ok`.

## Источники

- `oberon_verifier/verifier.py`: `eval_spec_function`, `eval_derived_loop`,
  `check_postconditions`, `_solve_obligation`, `verify_module`,
  `_apply_helper_dependencies`.
- `oberon_verifier/smt.py`: `SMTBuilder.used_functions`, `build_query`,
  `build_unfold_once_query`, `_split_top_level`, `SolverBackend.check`, `_check_plain`.
- Прогоны 22.12.2026: `scripts/golden.py --smt --check`, `bin/obv test`,
  `python3 -m unittest discover -s tests`, `scripts/check_obnc.sh`.
