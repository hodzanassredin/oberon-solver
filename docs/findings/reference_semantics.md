# Сверка правил WP/VC с опубликованной формальной семантикой Oberon

Дата: 2026-12-24. Код верификатора не менялся. Номера строк даны по
`bb/Obv/Mod/Vc.cp` на коммите 22d99f9, если файл не указан. Воспроизводители
лежат в `tests/refsem/`. Их запускали командой `bin/obv verify FILE [флаги]`.

## 1. Источники и их доступность

| Источник | Доступность | Что из него взято |
|---|---|---|
| P. W. Kutter, A. Pierantonio, *The Formal Specification of Oberon*, J.UCS 3(5) 1997, 443–503 | **Полный текст доступен.** PDF: `https://jucs.org/jucs_3_5/specification_oberon/Kutter_P_W_1.pdf`, 61 с., прочитан целиком. | Динамическая семантика (Montages/ASM) для Oberon (1990), но **не для Oberon-07**: в статье нет FOR, ASSERT/HALT, BYTE и стандартных процедур (INC, INCL, CHR и т. п.), а WITH есть. Правила: O2.D.5–D.8 (арифметика), O2.M.5 (унарный знак), O2.M.8–M.14 (управляющие операторы), O2.M.18 (индекс), разд. 2.6 (селектор поля, NIL), O4.M.3/M.4 (вызов, VAR/value), O4.M.9 (RETURN), O5.M.6/M.7/M.9 (guard, IS, WITH). |
| D. Naumann, *Predicate transformer semantics of a higher-order imperative language with record subtyping*, SCP 41(1) 2001, 1–51 | **Полный текст получен лишь частично.** Ссылки на препринт (`cs.stevens.edu/~naumann/publications/semho.ps.gz`, `semhoTech.ps`) не открываются: сайт недоступен. Страница на ScienceDirect отдала оглавление и выдержки, формулы в них искажены при извлечении. | Оглавление (разд. 3.2 «Typing rules», 3.3 «Procedure expressions and calls», 6.1–6.3 «Calls of procedure constants/variables», 8.1 «Interference», 8.2 «Type extension»). Важное для нас ограничение правила (call): VAR-аргументы (result) попарно различны и **не совпадают с внешними (глобальными) переменными вызываемой процедуры**. Модель тотальной корректности: аборт = ложное предусловие. Точных формул WP я не цитирую, потому что не видел их в чистом виде. |
| Xi Zhao, Zuhao Liu, *Agentic formalisation of compiler construction grounded in executable semantics*, alphaXiv 2612 (дек. 2026) | **Статья доступна** (`https://alphaxiv.org/abs/2612.agentic-formalisation-compiler-construction.pdf`, есть и `.md`). **Публичного репозитория с кодом нет.** В разделе «Code availability» перечислены 69 модулей Lean 4.36.0 (`Wirth/`), `transfer/`, `osg_audit/OsgWordAudit.lean`, `tools/` и каталог `wirth-lean/` «в сопроводительном архиве». URL архива и лицензия **не указаны**. Поиск по GitHub (wirth-lean, Wirth.Book) ничего не нашёл. | См. разд. 5. |

## 2. CP и Oberon-07: что важно для сверки

- В CP можно писать несколько RETURN и выходить из LOOP через EXIT. В Oberon-07
  LOOP/EXIT нет, а RETURN стоит только в конце функции. Мы сводим досрочный
  RETURN и EXIT к флагам условия цикла (`CpLower.cp:135,154,344,389`,
  `Vc.cp:5659`). Kutter моделирует RETURN (O4.M.9) и EXIT (O2.M.10) прямым
  переходом. По смыслу это совпадает.
- В CP `INTEGER` 32-битный, `LONGINT` 64-битный, а BYTE и SHORTINT при
  сужении переносятся по модулю без трапа (`Narrow`, 1944). У Kutter диапазоны
  задаёт абстрактное `t.Min/t.Max` (O2.D.6), а любой выход за диапазон даёт
  RunTimeError. Тихого сужения у Kutter нет: в Oberon (1990) SHORT проверяет
  диапазон.
- У Kutter DIV определён как «целая часть результата деления» (O2.D.4). Буквально
  это усечение к нулю, и это расходится с отчётом Oberon (floor). Мы следуем
  отчёту Oberon-07 и SMT `div`/`mod`: при положительном делителе это floor.
  Здесь неточен сам эталон, а не мы.
- FOR (Oberon-07, а для CP FOR с BY) Kutter не описывает.

## 3. Таблица соответствия

Обозначения: **=** совпадает; **≥** мы строже эталона (это полнота, а не
корректность); **≠** расхождение; **—** эталон конструкцию не покрывает.

### 3.1 Присваивание, массивы, записи, указатели

| Конструкция | Наше правило | Эталон | Итог |
|---|---|---|---|
| `x := e` (скаляр) | `ExecStmt`, затем `Write`/`WriteImpl` 4089–4181: подстановка в env (SSA) | Kutter O1 (Assignment, COPY-сервис 2.1); Naumann разд. 6, `[x↦e]φ` | = |
| Индекс `a[i]` (чтение и запись) | `AddBounds` 1973: `0 ≤ i < LEN`; вызывается в 3686 и 4148 | Kutter O2.M.18: `Index ≥ LENGTH or Index < 0` → RunTimeError | = |
| Индекс через указатель на массив | `NilCheck` 3666/3680, затем `AddBounds` | O2.M.18, ветка POINTER: при Nil → RunTimeError | = |
| `p^.f`, `p.f` | `NilCheck` 1510 (`p ≠ 0`); вызовы 1663, 3717, 4062, 4114, 4141 | Kutter разд. 2.6 (IndirectSelector): при Nil → RunTimeError | = |
| NEW | `ExecNew` 5099 | Kutter O1 NewStatement; новый указатель ≠ Nil, поля-указатели = Nil | = (по коду ExecNew) |
| Присваивание строк и открытых массивов | `ExecStringAssignment` 5173 («string fits into array»), `OpenArrayAssignment` 5197 | Kutter O4.C.6 запрещает присваивать открытые массивы статически. Строковых присваиваний у Kutter нет. | — (наше правило шире эталона) |

### 3.2 Проверки типа и охраны

| Конструкция | Наше правило | Эталон | Итог |
|---|---|---|---|
| `p IS T` (указатель) | `TypeTestTerm` 1468: `p ≠ 0 ∧ ext[T][tag[p]]` | Kutter O5.M.7: TRUE, если объект можно трактовать как T | = (NIL IS T даёт FALSE) |
| `r IS T` (запись) | 3758–3770 и `RecordDynType` 3263. Динамический тип равен статическому, но вызовы специализируются по типу фактического аргумента («P [r: Ext]») | O5.M.7 | = Проверено воспроизводителем `var_record_is.obn`: ASSERT(FALSE) под `r IS Ext` дал failed в специализации `P [r: Ext]`. |
| `p(T)` (охрана указателя) | `EvalTypeGuard` 3294: обязательство `TypeTestTerm` выдаётся, только если статический тип p **не** расширяет T | O5.M.6: если `Value As T = undef` (в том числе при Nil), → RunTimeError | **≠ (низкая).** Охрана с T, равным статическому типу (или его базе), при `p = NIL` у нас не даёт обязательства. См. D2. |
| `r(T)` (охрана записи) | 3307–3313: если динамический тип не расширяет T, обязательство `false` | O5.M.6 | = |
| WITH (Oberon/CP) | Сводится к охране | O5.M.9 | = (по построению) |

### 3.3 Процедуры

| Конструкция | Наше правило | Эталон | Итог |
|---|---|---|---|
| Value-параметр | Значение копируется в EvalArg (2490) | Kutter O4.M.4 (ValueParamObj: CREATE+COPY) | = |
| VAR-параметр | `Freeze` и запись обратно, `ExecCall` 4962–5099 | O4.M.4 (VariableParamObj: AssocOBJ := actual.AssocOBJ, то есть ссылка) | = при отсутствии алиасинга |
| Алиасинг VAR и VAR | 4996–5005 (и 6568–6575): `ChainsAlias` → обязательство «VAR arguments #i and #j of P are distinct» (`ObvVc.VarDistinct`: разные поля, `i # j`, `p # q`; было — отказ «aliasing VAR arguments are not supported», TASK.md 18) | Naumann rule (call): result-аргументы попарно различны | = |
| **Алиасинг VAR и глобала, который пишет вызываемая процедура** | **Не проверяется.** Контрактный вызов (4962–5099) хавочит глобалы и VAR-аргумент как независимые ячейки, затем предполагает `ensures` | Naumann rule (call): «no aliasing between w and externals of e». Kutter O4.M.4: VAR — это ссылка, обе записи идут в одну ячейку | **≠ (высокая, корректность).** См. D1. |
| Процедурная переменная | `ExecIndirectCall` 2546: обязательство «procedure variable is not NIL», затем контракт типа (`pt.contract`) | Naumann разд. 6.2, 8.3: вызов переменной через wp её значения, рассуждение через спецификацию типа. Kutter 4.4: процедурный тип ведёт себя как ground type | = (если контракт типа выполняется для всех присваиваемых значений; это проверяет `EmitRefinement` 2334) |
| Методы (CP) | `HavocMethodCall` 4920; NIL-проверка получателя 4931 | — (у Kutter и Naumann нет методов, связанных с типом) | — |
| RETURN | `ExecReturn` 5148; в CP досрочный RETURN идёт через CpLower | Kutter O4.M.9; O4.C.18: в функции есть хотя бы один RETURN | = |

### 3.4 Управляющие операторы

| Конструкция | Наше правило | Эталон | Итог |
|---|---|---|---|
| IF/ELSIF | `ExecIf` 4459 | O2.M.11/M.12 | = |
| WHILE | `ExecWhile` 4550 (инвариант: entry, preservation, havoc ModifiedVars) | O2.M.8 | = (частичная корректность плюс variant, если задан) |
| REPEAT | `ExecRepeat` 4684: сводится к телу с `WHILE ~cond` | O2.M.9 | = |
| LOOP/EXIT | CpLower (флаги, затем WHILE) | O2.M.10 | = |
| CASE без ELSE | `ExecCase` 4486: обязательство «CASE exhaustive» = дизъюнкция меток (4527) | O2.M.14: DoAbort → RunTimeError | = Проверено воспроизводителем `case_nomatch.obn`: failed. |
| FOR | `ExecFor` 4631: `WHILE v <= end'` с `end'`, вычисленным один раз; инвариант `v >= start`; шаг через обычное `+` | — (у Kutter FOR нет) | — При `--check-overflow` последний шаг v+1 при end = MAX(INTEGER) даёт failed «integer overflow» (`for_maxint.obn`), как в OBNC. Без флага цикл считается завершающимся, см. D3. |

### 3.5 Арифметика, множества, CHAR

| Конструкция | Наше правило | Эталон | Итог |
|---|---|---|---|
| `+ - *` (контрактный режим) | 3227–3230: обязательство `AddOverflowT` (1937) **только с `--check-overflow`** | Kutter O2.D.7: выход из `ContainedIn StaticType` → RunTimeError | **≠ по умолчанию (средняя, задокументированный выбор, README «Переполнение в контрактном режиме»).** С флагом = |
| `+ - *` (`--safety`) | `SafetyArith` 3152: всегда 32/64 бита | O2.D.7 | = |
| Унарный минус | 3753–3756: overflow только с флагом | O2.M.5 (Sign с проверкой диапазона) | как строкой выше. `neg_min.obn`: без флага obligations = [], с флагом failed |
| DIV, MOD (контракт) | 3218–3224: обязательство `b > 0` («positive divisor»), SMT `div`/`mod` | O2.D.8: DIV при `Right = 0` → RunTimeError; MOD (O2.D.5) без проверки (!) | ≥ (мы строже: отрицательный делитель запрещён) |
| DIV, MOD (safety) | 3172–3186: `b ≠ 0`; для DIV `¬(a = MIN ∧ b = −1)`; при b < 0 значение абстрагировано | O2.D.8 (ноль и переполнение) | = для DIV. Для MOD с нулём у Kutter проверки нет, и это пробел эталона. |
| Знак DIV/MOD | SMT `div`/`mod` евклидовы, то есть floor при b > 0 | Kutter: «integer part», буквально усечение | Неточен эталон, мы соответствуем отчёту O7. `divmod_neg.obn`: -7 DIV 2 = -4, -7 MOD 2 = 1, оба proved |
| Сужение BYTE/SHORTINT (CP) | `Narrow` 1944: перенос по модулю; при `--check-overflow` «narrowing wraps» | Kutter: любой выход за диапазон → RunTimeError | ≠ намеренно: семантика BlackBox. Только для CP. |
| SET `+ - * /` | 3192–3200: битовые операции bv32 | Kutter O2: Apply в «обычном математическом смысле» | = |
| `i IN s`, INCL/EXCL | `SetElement` 3104: обязательство `0 ≤ i < 32` | — (у Kutter стандартных процедур нет, выход за диапазон для IN не оговорён) | — Проверено воспроизводителем `set_range.obn`: failed |
| CHR | 2208: «CHR range» | — | — Проверено воспроизводителем `char_chr.obn`: failed |
| Сравнение CHAR | 3247 | O2 Apply | = |
| Строки `s = t` (CP) | `StrEquality` 1983; `$`, `EvalStrCopy` 3019 («string is 0X-terminated») | — | — |

## 4. Найденные расхождения

### D1. Контрактный вызов не учитывает алиасинг VAR-аргумента с глобалом, который меняет вызываемая процедура. Серьёзность: высокая, ложное «proved»

Воспроизводитель: `tests/refsem/var_global_alias.obn`.

```oberon
VAR g*: INTEGER;
PROCEDURE P*(VAR x: INTEGER);
(*@ ensures: (g = 1) & (x = 2) *)
BEGIN g := 1; x := 2 END P;
PROCEDURE Q*;
BEGIN P(g); ASSERT(g = 1); ASSERT(FALSE) END Q;
```

`bin/obv verify tests/refsem/var_global_alias.obn` (и с `--check-overflow`)
выдаёт: P postcondition proved, **Q ASSERT(g = 1) proved, Q ASSERT(FALSE)
proved**. На самом деле после `P(g)` значение g = 2 (Kutter O4.M.4: x
ссылается на ячейку g). Постусловие P верно только без алиасинга. На месте
вызова оно даёт `g = 1 ∧ g = 2`, это ложь, и дальше доказывается что угодно.

Контроль. В `var_global_alias2.obn` у P нет контракта, вызов раскрывается, и
ASSERT честно даёт failed. `--safety` на `var_global_alias.obn` тоже даёт
FAIL, «CONFIRMED: assertion failure». Значит, дыра только в контрактном
(модульном) правиле вызова.

Место: `ExecCall` 4996–5005 (так же `AbstractCall`/`InlineCall`
6568–6575) проверяет только алиасинг VAR и VAR. Naumann (rule (call), разд.
3.3) требует, чтобы VAR-аргумент не пересекался с внешними переменными
вызываемой процедуры. Нужно либо отвергать такие вызовы (`CalleeEffects`
4343 даёт множество записываемых глобалов), либо моделировать их честно.

### D2. Охрана `p(T)` при статическом типе, расширяющем T, не проверяет NIL. Серьёзность: низкая

Воспроизводитель: `tests/refsem/nil_guard.obn`: `p := NIL; q := p(P)` даёт
0 обязательств и в контрактном режиме, и в `--safety`. У Kutter (O5.M.6)
выражение `Nil As T` равно undef, и это RunTimeError. Компиляторы (OBNC,
BlackBox) такую тривиальную охрану обычно опускают, а ошибка всплывёт при
разыменовании q, где NilCheck есть. На безопасность программы это почти не
влияет, но это расхождение с эталоном. Место: `EvalTypeGuard` 3318.

### D3. По умолчанию INTEGER в контрактном режиме — математическое целое. Серьёзность: средняя, это задокументированный выбор

Воспроизводители: `overflow_default.obn` (`RETURN x + 1` с `ensures result > x`
даёт proved, а с `--check-overflow` failed «integer overflow»), `neg_min.obn`,
`for_maxint.obn`. Kutter O2.D.7 и O2.M.5 требуют RunTimeError при выходе за
диапазон. Это не скрытая ошибка (README, раздел про `--check-overflow`), но
вывод «proved» без флага нельзя считать доказательством отсутствия трапа на
32-битной машине. Режим `--safety` 32/64-битный всегда. Стоит явно отметить
это в TCB.md, если там этого ещё нет.

### Не расхождения (проверено)

- DIV/MOD с отрицательными операндами: floor, совпадает с отчётом O7.
- CASE без подходящей метки, индексы, NIL, IN/INCL, CHR: обязательства есть,
  воспроизводители дают failed там, где эталон даёт RunTimeError.
- IS для VAR-записи: специализация по динамическому типу работает.

## 5. Можно ли переиспользовать Zhao/Liu для нашего Lean-бэкенда

`bb/Obv/Mod/Lean.cp` (ветка worktree-agent-a438a13a6b6212cbd, есть и в
текущей) переводит **леммы спецификаций** (замкнутые SMT-термы над
`define-fun-rec`) в теоремы Lean 4 без Mathlib. Семантики Oberon в Lean у нас
нет: Lean проверяет только логические факты, а правила WP остаются в TCB.

Что предлагает Zhao/Liu:
- Lean 4.36.0 без Mathlib, 69 модулей, около 25 тыс. строк. Это синтаксис,
  вывод и исполняемая семантика **Oberon-0** (подмножество: INTEGER, BOOLEAN,
  массивы, записи, процедуры с VAR, WHILE/IF/REPEAT; нет указателей, NIL,
  расширения типов, процедурных переменных, SET/CHAR-строк, CP-конструкций).
  Сюда же входят компилятор в RISC5 и теоремы о нём (глава 10.1).
- По словам авторов, есть пробелы: «bounded integer arithmetic omitting
  LONGINT overflow», доказательства с ограничением «fuel».

Вывод:
1. **Сейчас переиспользовать нельзя**: кода в открытом доступе нет, URL архива
   и лицензия не опубликованы. Без лицензии брать код нельзя даже при наличии
   архива. Нужно писать авторам (liuzuhao@inspur.com).
2. **Технически** совпадает версия Lean (ядро, без Mathlib) и подход «Int и
   функции вместо массивов». Их исполняемая семантика Oberon-0 могла бы стать
   эталоном для **сертификации правил WP** на подмножестве. Для этого нужна
   теорема «наш VC валиден ⇒ программа в их семантике не застревает и
   выполняет постусловие». Сейчас этого нет ни у нас, ни у них, это отдельный
   большой проект. Покрытие Oberon-0 не включает как раз те места, где
   найдены D1/D2 (указатели, охраны, глобалы под VAR).
3. Практичнее взять из их работы **методику** (дифференциальный аудит
   «теорема ↔ печатный текст ↔ исполнение»): сверять наши VC с исполнением
   (у нас это уже `--safety` с CONFIRMED и `bin/obv instrument`).

## 6. Воспроизводители (tests/refsem/)

| Файл | Флаги | Результат |
|---|---|---|
| var_global_alias.obn | — / `--check-overflow` | ASSERT(FALSE) **proved** (D1) |
| var_global_alias.obn | `--safety` | FAIL, CONFIRMED |
| var_global_alias2.obn | — | ASSERT failed (контроль) |
| nil_guard.obn | — / `--safety` | 0 обязательств (D2) |
| overflow_default.obn | — / `--check-overflow` | proved / overflow failed (D3) |
| neg_min.obn | — / `--check-overflow` | 0 обязательств / overflow failed (D3) |
| for_maxint.obn | — / `--check-overflow` | proved / overflow failed (D3) |
| var_record_is.obn | — | `P [r: Ext]` ASSERT failed (норма) |
| divmod_neg.obn | — | оба ASSERT proved (норма) |
| case_nomatch.obn | — | CASE exhaustive failed (норма) |
| set_range.obn | — | set element range failed (норма) |
| char_chr.obn | — | CHR range failed (норма) |
