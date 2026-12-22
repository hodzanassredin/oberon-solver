# 0010. M7: стек доказательств в CP — ядро, оракул, движок, кэш лемм, --certify, --bitvec

Статус: принято (веха M7 закрыта). Дата: 22.12.2026.

## Задача

Перенести в Component Pascal proof-конвейер Python: `fol`, `smt_fol`, `spec_fol`,
`proof_kernel`, `proof_oracle`, `proof_engine` (кэш лемм с ключами версий),
`proof_agent` (внешний агент с тайм-аутом и убийством группы процессов),
`proof_json`, `proof_cli`, `certify`; а также `verify --certify` (cvc5 + carcara)
и `verify --bitvec`.

Приёмка: на обязательствах, которые Python отдаёт proof-движку, CP даёт те же
вердикты (ключевой случай — goal 114: лемма берётся из кэша и заново проверяется
ядром CP); результаты ядра совпадают, включая подменённые доказательства, порченые
леммы и смену версий; кэш, записанный CP, байт в байт совпадает с Python; сводки
certify совпадают на примерах. Ядро — TCB: порт построчный, описан в `TCB.md`
как «ядро CP».

## Решение

1. **Модули** (`bb/Obv/Mod`, порядок сборки — `MODS` в `scripts/bb_setup.sh`):
   - `ObvJson` — дерево JSON и запись как `json.dumps(indent=2, sort_keys=True,
     ensure_ascii=False)` и компактная (`separators=(",", ":")`) — байт в байт;
     разбор с сообщениями `JSONDecodeError`; рекурсия без предела 64 у `JsonWrite`
     из active_bb (проверено на вложенности 250).
   - `ObvSha256` — ключи кэша (`sha256` компактного отсортированного JSON пакета).
   - `ObvFol` (TCB) — термы FOL, сорта, подстановка, раскрытие определений.
   - `ObvProof`, `ObvKernel` (TCB) — proof term и структурное ядро.
   - `ObvProofJson` — JSON формул и доказательств.
   - `ObvOracle` — `SmtOracle` (сессия `ObvSmt.Solver`) и `ProofCertifier`.
   - `ObvPacket` — `HandoffPacket` (проверка, ключ, `is_closed`, классификация).
   - `ObvAgent` — `HeuristicAgent` и внешний агент.
   - `ObvEngine` — кэш и `ProofEngine.prove` (четыре шага и ревалидация).
   - `ObvSmtFol`, `ObvSpecFol` — мост SMT-термов VC в FOL и определения helper-ов.
   - `ObvProveCli` — `bin/obv prove PACKET [флаги]` с выводом `proof_cli`.
   - `ObvCertify` — `--certify`.
2. **Исключения.** Ошибки Python (`KernelError`, `ConversionError`, тайм-аут) —
   флаг `ObvFol.Raise(kind, msg)` / `Ok()` / `Clear()`; вызывающий проверяет флаг
   после каждой операции. В ядре ошибка всегда даёт отказ.
3. **Пустые кортежи.** BlackBox ловушкой отвечает на `NEW(a, 0)`, поэтому пустые
   `F.Exprs`/`F.Vars` — `NIL`, длина — `F.N`/`F.NV`, не `LEN`.
4. **Кэш.** `Cache.Save` пишет во временный файл и делает `rename` (libc), как
   `os.replace`. Версии: tool `0.3.0`, kernel `1`, `z3_binary` — строка
   `z3 --version` (кэшируется), `z3_python` — `"not installed"` (в CP нет z3py;
   при той же установке Python пишет то же). Предупреждения
   `CACHE_ENTRY_UNRECOVERABLE`, `LEGACY_UNRECOVERABLE`, `STALE_LEMMA_UNRECOVERABLE`
   копятся в `ObvEngine.warnings` и печатаются в stderr как `warning: ...`.
5. **Внешний агент.** `/bin/sh -c CMD` через `ObvProc` в новой сессии (`setsid`),
   stdin — JSON пакета, stderr — во временный файл; по тайм-ауту `kill(-pid)`
   убивает всю группу. Сообщения тайм-аутов — как у Python (`agent timed out
   after Xs` / `external agent timed out: Command ... timed out after X seconds`).
6. **`verify`.** `ObvCli.SolveWithEngine` повторяет `_solve_obligation`: кванторные
   обязательства идут в движок (пакет — `ObvSmtFol.PacketFor`, определения —
   `ObvSpecFol.Definitions`), иначе — прежний путь Z3. `--reasons` добавляет
   причину каждого обязательства в JSON (для сверки; по умолчанию выключено, вывод
   M4–M6 не изменился). `--agent-cmd-file`, `--agent-timeout-ms`.
7. **`--bitvec[=W]`.** `ObvSmt.SetBitvec`: сорт `(_ BitVec W)`, перевод термов и
   операций как `translate_bv_term`; unfold-once и Reach пропускаются; ошибка
   перевода даёт unknown с причиной `bitvec translation failed: ...`. В режиме
   bitvec движок выключен, как в Python. Reach/ListLen и LSL/ASR/ROR дают те же
   ошибки, что Python.
8. **`--certify`.** `ObvCertify` пишет `qNNNNN.smt2`, запускает cvc5 с флагами
   Python и carcara (повтор с доп. флагами), считает классы. Обязательства с
   причиной «proof engine» считаются «kernel-checked (not re-run)». Отчёты
   `verify_invariant_strengthening` в Python без builder — в CP это поле
   `Report.noBuilder`, и такие обязательства идут в «not confirmed by cvc5»
   («no SMT query recorded»).

## Сверка

- `prove`: goal 114, замкнутый, простой и ложный пакеты; plain / `--json` /
  `--show-proof`; цикл кэша fresh → cache → cached_lemma → smt; повтор goal 114
  (метод `cache`, ядро CP перепроверяет); устаревшие версии (ревалидация); подмена
  proof (отказ ядра, повторное доказательство); legacy-записи; порченые леммы;
  внешние агенты (пустой ответ, плохой proof, код 3, тайм-аут). Все выводы и
  файлы кэша совпадают байт в байт.
- Движок в `verify`: 770 обязательств на 5 примерах (`binary_search_spec`,
  `rattle/first_zero{,_bad}`, `rattle/inflate{,_bad}`), из них 64 через движок;
  статусы и причины совпадают (эталоны `tests/golden/proof`).
- `--bitvec`: 20/20 примеров совпадают (`tests/golden/bitvec`).
- `--certify`: сводки совпадают на всех примерах `examples/` и `pure/`
  (эталоны — 10 случаев в `tests/golden/certify`).

Тесты: `tests/test_bb_proof.py`, `bb/Obv_dev/Mod/Proof.cp` (`Obv_devProof`: JSON,
SHA-256, правила ядра как в KernelTests, JSON термов, кэш). Эталоны:
`scripts/golden.py --bitvec | --proof | --certify [--check]`.

## Расхождения с Python (осознанные)

- **Встроенный агент не прерывается.** В Python `HeuristicAgent` работает в потоке
  с тайм-аутом; в BlackBox нет потоков, поэтому тайм-аут движка ограничивает только
  внешний агент и запросы Z3. Встроенный агент детерминирован и ограничен
  `max_attempts`, на практике укладывается в доли секунды.
- **Плохие входы `prove`.** На двух порченых пакетах Python падает с трассировкой;
  CP завершает работу с кодом 2 и сообщением.
- **`--bitvec` на `examples/owned_ring.obn`.** Python падает (`TypeError:
  unhashable list` в `translate_bv_term`); случай исключён из эталонов.
- **`file` в JSON `verify`.** CP печатает путь так, как его передали `bin/obv`;
  эталоны и тесты передают относительный путь.
- **Длина файла в HostFiles.** В этой сборке BlackBox `Files` возвращает длину по
  модулю 65536; `ObvJsonIo.ReadFile` теперь читает через libc `open/read`.
- **Предупреждения.** В Python это `warnings.warn` (формат зависит от фильтров);
  в CP — строка `warning: <текст>` в stderr. Текст сообщения тот же.

## Что осталось

- M8: источник ролей для входа CP (роли ASSERT без Python).
- M9: убрать Python — эталоны пока порождает Python (`scripts/golden.py`), а тесты
  `test_bb_proof.py` сверяют CP с живым Python.
