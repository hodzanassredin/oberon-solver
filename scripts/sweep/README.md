# Прогон всего active_bb (режим безопасности CP)

Воспроизводит таблицу покрытия `docs/findings/active_bb_coverage.md`, список FAIL
`docs/findings/active_bb_fails.tsv` и раздел «Покрытие всего active_bb» в `docs/findings/active_bb.md`.

```
scripts/sweep/sweep.sh                     # все этапы
scripts/sweep/sweep.sh report              # только отчёт по готовым результатам
JOBS=8 TMO=120 scripts/sweep/sweep.sh check verify rerun report
```

Переменные (все необязательны):

| переменная | по умолчанию | смысл |
|---|---|---|
| `ACTIVE_BB` | `../active_bb` от корня репозитория | дерево BlackBox (только чтение) |
| `SWEEP_OUT` | `.work/sweep` | все результаты прогона |
| `JOBS` | 16 | параллельных процессов |
| `TMO` / `TMO2` | 180 / 600 | внешний тайм-аут модуля, с: первый проход / повтор тайм-аутов |
| `SWEEP_BUDGET` | 1 | 0 — без `--budget`/`--deadline` (как прогоны до ADR 0012 п. 33) |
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
   (`ver.sh`, заглушки — набор из `sel/`), с `--budget TMO/6 --deadline TMO*85/100`: модуль отдаёт частичный итог (процедура сверх
   бюджета — `SKIPPED` или её обязательства `unknown`) до внешнего тайм-аута.
6. `rerun` — `ver2.tsv`: тайм-ауты первого прохода с `TMO2`.
7. `report` — `report.py` (таблица, `summary.txt`), `fails.py` (классы FAIL; ручной разбор — словари
   `CONFIRMED`/`MANUAL` в начале файла), `doc.py` (пишет `docs/findings/active_bb_coverage.md`,
   `docs/findings/active_bb_fails.tsv` и `$SWEEP_OUT/docsec.md` — раздел для `active_bb.md`, вставляется руками).

Строка `ver*.tsv`: путь, код выхода (`rc=124` — внешний тайм-аут), `Total: …`, число `SKIPPED`, секунды,
первая строка с `error`. Полный вывод модуля — `out/__<путь с _ вместо / и .>.txt`.

Время (24 ядра): с бюджетом и `JOBS=10` — первый проход ≈ 75 мин, повтор — только модули, что не уложились
(в прогоне 3 их было 3, ≈ 10 мин). Без бюджета (`SWEEP_BUDGET=0`, `JOBS=16`): ≈ 45 мин + повтор ≈ 170 тайм-аутов
по 600 с — ещё 2–3 ч.
