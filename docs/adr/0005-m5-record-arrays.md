# 0005. M5, этап 1: массивы записей и проверки типа записей в CP

Статус: принято (частично выполненная веха M5). Дата: 22.12.2026.

## Задача

Веха M5 плана порта (`docs/port/blackbox.md`, ADR 0004 «Что осталось»): довести `ObvVc`
до всех 41 примера контрактного режима. Объём вехи (помощники и `define-fun-rec`, куча,
процедурные переменные, Reach/ListLen, объектные инварианты, SET/REAL/строки/SYSTEM,
заглушки импорта, `--pure`, многоступенчатый `SolverBackend.check`) больше одного шага.
Поэтому веха делится на этапы. Каждый этап оставляет эталоны зелёными, и по каждому
примеру можно сказать, совпадает ли текст.

## Решение (этап 1)

1. **Массивы записей (`RecArrayVal`).** В CP это не отдельный тип. Это `ArrVal` с непустым
   `cols` (поле -> столбец `ArrVal`, рекурсивно для вложенных массивов записей), длина
   общая. Порядок столбцов задают `all_fields` самой внутренней записи (`record_columns`),
   а не порядок слотов `ObvMap`; поэтому объявления и факты идут в том же порядке, что в
   Python. Так перенесены `fresh_value` (в том числе открытый массив записей с общей
   `_len`), `reject_invariant_elements`, `havoc_value`, `project_element`,
   `update_element`, `_value_equality`, `_name_large` и `zero_facts`. Все проверки
   `IS ArrVal` (LEN, границы, VAR-фактические, длина при записи после вызова) работают
   без изменений.
2. **`IS`, охраны типа записей.** `r IS T`, `r(T)` (как `A.TypeGuard` и как вызов
   `v(T)`, `is_guard_call`) и запись `r(T).f := x` перенесены из
   `record_dynamic_type`, `eval_type_guard` и `_write_lvalue_impl`. Динамический тип
   известен, потому что VAR-параметр проверяется по одному варианту на тип (M4). Значения
   `p^` (inexact) и типы вне замкнутого мира дают ошибку, как в Python. Указательные `IS`
   и охраны остаются `unsupported` до этапа «куча».
3. **Эталон.** `examples__record_arrays` добавлен в `SMT_CASES`: текст запросов
   совпадает байт в байт, вердикты совпадают.

## Рассмотренные варианты

**Отдельный тип `RecArrVal`.** Отвергнуто: пришлось бы править все места, где массив
проверяется через `IS ArrVal`. Ветвление по `cols # NIL` есть только там, где Python
различает `ArrayVal` и `RecArrayVal`.

**Сделать всю M5 одним шагом.** Отвергнуто: без промежуточных эталонов большое
расхождение текста трудно локализовать.

## Следствия

- CP совпадает с Python (текст и вердикты) на 16 из 41 примера; сверки «только по
  вердикту» пока нет.
- `python3 -m unittest discover -s tests`: 296 OK; `bin/obv test`: 36 пройдено;
  `scripts/golden.py --smt --check`: всё `ok`.

## Что осталось в M5

Порядок этапов (по убыванию числа примеров, которые этап открывает):

1. Помощники и спецификационные функции: `eval_spec_function`, `eval_derived_loop`
   (`define-fun-rec` в `SmtBuilder.fun_definitions` и `build_query`), обязательство
   `helper_equivalence`, `_apply_helper_dependencies`, повтор с `unfold_once`. Открывает
   `binary_search_spec` и `rattle/adler32*`, `huffman*`, `inflate*` (вместе с SET и
   строками).
2. Многоступенчатый `SolverBackend.check` (слабый запрос -> экземпляры -> усиленные ->
   полный). Где Python решает так, сверка идёт по вердикту (ADR 0004), а не по тексту.
3. Куча (`HeapLayout`, NEW, поля указателей, `$tag`, указательные IS и охраны),
   процедурные переменные, объектные инварианты и ghost-владение, Reach/ListLen с
   ограниченным поиском: `dynamic_dispatch`, `list_reach`, `owned_ring`, `piece_ring`,
   `text_objects`.
4. SYSTEM (`system_memory`), заглушки импорта.
5. `--pure` (11 примеров `examples/pure`): вывод `decreases`, зависящий от z3.

Путь proof engine (FOL, ядро, агент) — M7. До неё CP может отвечать UNKNOWN там, где
Python доказывает через proof engine, но не должен отвечать PROVED там, где Python этого
не делает.

## Источники

- `oberon_verifier/verifier.py` (`RecArrayVal`, `fresh_value`, `project_element`,
  `update_element`, `record_dynamic_type`, `eval_type_guard`), `typesys.record_columns`.
- Прогоны 22.12.2026: `scripts/golden.py --smt --check`, `bin/obv test`,
  `python3 -m unittest discover -s tests`.
