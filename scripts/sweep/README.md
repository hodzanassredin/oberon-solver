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
| `SWEEP_QUERIES` / `SWEEP_WORK` / `SWEEP_MWORK` | 4000 / 60 / 360 | `--query-budget` (запросов z3 на процедуру), `--work-budget` / `--module-work-budget` (мера работы на процедуру / модуль, с; ADR 0012 п. 54, 55) |
| `VER_FLAGS` | — | лишние флаги `bin/obv verify` |
| `SWEEP_BASE` | — | для `doc.py`: каталог прежнего прогона (его `summary.txt`) — строка сравнения в разделе |
| `SWEEP_ANN` | `corpus_layer/active_bb` | слой аннотаций (`<Модуль>.ann`: политика модулей без `Formal`, formal-module.md, раздел 19) для `stubgen`, `check`, `verify`; пусто — без слоя |
| `OBV_WORK` | `$SWEEP_OUT/bb` после `snapshot` | мир BlackBox, которым идёт проверка |

Этапы (`sweep.sh [этап...]`):

1. `snapshot` — копия `.work/bb` в `$SWEEP_OUT/bb`; все команды прогона идут через `OBV_WORK`,
   так что пересборка верификатора (`bin/obv setup`, гейт) во время прогона его не меняет.
2. `list` — `cps.txt`: все `.cp` дерева (без `*/.work/*`).
3. `stubs` — `gen/`: заглушки всех модулей дерева, `bin/obv stubgen` (варианты Mod64, Mod, Mod64Active, ModActive);
   `genMod/`, `genModActive/`, `genMod64Active/`, `genModWin/` — свой вариант первым (`--order=…`, ADR 0012 п. 40). Ручные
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

Строка `ver*.tsv`: путь, код выхода (`rc=124` — внешний тайм-аут; `rc=4` — всё доказано, но есть `SKIPPED`; модуль с `Total:` считается проверенным при любом коде, `summary.txt` — строка `skipped`), `Total: …`, число `SKIPPED`, секунды,
первая строка с `error`. Полный вывод модуля — `out/__<путь с _ вместо / и .>.txt`.

Время (24 ядра, прогон 9): `JOBS=10` — первый проход ≈ 2 ч (самый долгий — `Obx/Actor16`, ≈ 18 мин), повтор
не понадобился. Страховки по часам (ADR 0012 п. 53–55) в прогоне 9 не сработали ни разу: `caps.txt` пуст, итог не
зависит от загрузки машины (93 модуля при `JOBS=10` и `JOBS=2` — байт в байт). Отладка зависаний z3:
`VER_FLAGS="--dump-hangs DIR"` (запросы, где сработали часы), `--dump-queries DIR` (все запросы с ответом и rlimit).
Не убивайте прогон через `pkill timeout`: `blackboxInt` остаётся сиротой и грузит машину (убивать группу процессов `ver.sh`).