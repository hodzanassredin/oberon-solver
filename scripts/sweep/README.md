# Прогон всего active_bb (режим безопасности CP)

Воспроизводит таблицу покрытия `docs/findings/active_bb_coverage.md`, список FAIL
`docs/findings/active_bb_fails.tsv` и раздел «Покрытие всего active_bb» в `docs/findings/active_bb.md`.

```
scripts/sweep/sweep.sh                     # все этапы
scripts/sweep/sweep.sh report              # только отчёт по готовым результатам
JOBS=10 scripts/sweep/sweep.sh check verify report
```

Переменные (все необязательны):

| переменная | по умолчанию | смысл |
|---|---|---|
| `ACTIVE_BB` | `../active_bb` от корня репозитория | дерево BlackBox (только чтение) |
| `SWEEP_OUT` | `.work/sweep` | все результаты прогона |
| `JOBS` | 10 | параллельных процессов |
| `TMO` / `TMO2` | 2400 / 3600 | внешний тайм-аут модуля, с (страховка): первый проход / повтор тайм-аутов |
| `SWEEP_BUDGET` | 1 | 0 — без бюджетов (как прогоны до ADR 0012 п. 33) |
| `SWEEP_QUERIES` / `SWEEP_WORK` / `SWEEP_MWORK` | 2000 / 40 / 120 | `--query-budget` (запросов z3 на процедуру), `--work-budget` / `--module-work-budget` (мера работы на процедуру / модуль, с; ADR 0012 п. 54) |
| `VER_FLAGS` | — | лишние флаги `bin/obv verify` |
| `SWEEP_BASE` | — | для `doc.py`: каталог прежнего прогона (его `summary.txt`) — строка сравнения в разделе |
| `OBV_WORK` | `$SWEEP_OUT/bb` после `snapshot` | мир BlackBox, которым идёт проверка |

Этапы (`sweep.sh [этап...]`):

1. `snapshot` — копия `.work/bb` в `$SWEEP_OUT/bb`; все команды прогона идут через `OBV_WORK`,
   так что пересборка верификатора (`bin/obv setup`, гейт) во время прогона его не меняет.
2. `list` — `cps.txt`: все `.cp` дерева (без `*/.work/*`).
3. `stubs` — `gen/`: заглушки всех модулей дерева, `bin/obv stubgen` (варианты Mod64, Mod, Mod64Active, ModActive);
   `genMod/`, `genModActive/`, `genMod64Active/` — свой вариант первым (`--order=…`, ADR 0012 п. 40). Ручные
   `tests/cp_real/stubs` при проверке приоритетнее, недостающие объявления берутся из сгенерированных (слияние).
4. `check` — `check.tsv`: первая ошибка `bin/obv check` или `OK` (`chk.sh`): сначала набор заглушек каталога
   варианта модуля (`Sub/ModActive/X.cp` — `genModActive`, не вариант — `gen`), затем остальные; выбор — `sel/<ключ>`.
5. `verify` — `ver1.tsv`, `out/*.txt`: `bin/obv verify --dialect cp --safety --keep-going` для всех `OK`
   (`ver.sh`, заглушки — набор из `sel/`), с детерминированными бюджетами (ADR 0012 п. 53–54) и страховкой
   `--deadline TMO*90/100`: процедура или модуль сверх бюджета — `SKIPPED` или обязательства `unknown`. Итог не зависит
   от загрузки машины, если в строке `Budget: …` вывода `0 emergency caps` (страховки по часам не сработали).
6. `rerun` — `ver2.tsv`: тайм-ауты первого прохода с `TMO2`.
7. `report` — `report.py` (таблица, `summary.txt`; `caps.txt` — модули, где сработала страховка по часам, их число —
   `caps_modules`), `fails.py` (классы FAIL; ручной разбор — словари
   `CONFIRMED`/`MANUAL` в начале файла), `doc.py` (пишет `docs/findings/active_bb_coverage.md`,
   `docs/findings/active_bb_fails.tsv` и `$SWEEP_OUT/docsec.md` — раздел для `active_bb.md`, вставляется руками).

Строка `ver*.tsv`: путь, код выхода (`rc=124` — внешний тайм-аут), `Total: …`, число `SKIPPED`, секунды,
первая строка с `error`. Полный вывод модуля — `out/__<путь с _ вместо / и .>.txt`.

Время (24 ядра, прогон 8): `JOBS=10` — первый проход ≈ 3 ч (тяжёлые модули доходят до бюджета модуля, COM-обёртки
`Ctl` — до страховки `--deadline`), повтор — только `rc=124` (в прогоне 8 их было 2). Модули со страховками по часам —
`caps.txt` (столбцы: путь, число срабатываний); их итог может зависеть от загрузки, остальных — нет. Не убивайте прогон
через `pkill timeout`: `blackboxInt` остаётся сиротой и грузит машину (убивать группу процессов `ver.sh`).
