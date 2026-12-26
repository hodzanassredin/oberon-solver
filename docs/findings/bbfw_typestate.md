# Typestate каркаса BlackBox на его клиентах (TASK.md 16.6, этапы 1–2)

Протоколы каркаса BlackBox (active_bb `main-obx`, только чтение) записаны спецификацией
заглушек и проверены на клиентах в `Text/`, `Std/`, `Form/`, `Dev/`.

**Итог (этапы 1–2):** настоящих ошибок протокола в клиентах нет; после этапа 2 протокол — 14 FAIL / 30 UNKNOWN, все артефакты (раздел «Замер»). Все FAIL и UNKNOWN по протоколу оказались
артефактами модели. Почти все из них — рамка вызова: любой вызов между `Begin` и `End` теряет призрачный
счётчик. Ручной разбор всех 52 мест `Begin*`
подтверждает: нет ни одного `RETURN`/`EXIT` между `Begin` и `End`, все пары закрываются на
каждом пути без трапа. Пути с трапом каркас чинит сам (см. «Траповые пути»). Числа прогона — в
разделе «Замер».

## Протокол (по коду каркаса)

| протокол | где | что требует каркас |
|---|---|---|
| скрипт | `Models.BeginScript/EndScript`, `Views.BeginScript/EndScript` → `Sequencers.Sequencer` (`Std/Windows.StdSequencer`) | `EndScript(script)`: `s.script = script` (трап 21), `s.nestLevel = script.level` (22); незакрытый скрипт оставляет `s.script # NIL`. Тогда следующие операции дописываются в висящий скрипт, а не в стек отмены. |
| модификация | `Models/Views.BeginModification/EndModification` | `EndModification`: `nestLevel > 0` (20), верх `modStack` — тот же `(store, type)` (21), на уровне 0 `script = NIL` (22) — LIFO-стек на домен, общий со скриптами |
| `Stores.Reader/Writer` | `Stores.cp` | `ConnectTo(f)`, `f # NIL`: `rd.rider = NIL` (20); `Read*`/`Write*`/`SetPos`/`Pos` разыменовывают `rd.rider` (трап NIL, если не подключён); `ConnectTo(NIL)` отключает |

## Как выражено (только существующие возможности верификатора)

- `scripts/bbfw/specstubs.py GEN OUT` дописывает спецификацию к выводу `stubgen` (`Models.def`,
  `Views.def`, `Stores.def`):
  - у `Models.Model` и `Views.View` появляются **призрачные поля** `obvScripts-`, `obvMods-` (только в
    заглушке);
  - `BeginScript` гарантирует `m.obvScripts = old(m.obvScripts) + 1`, `> 0`, а `obvMods` не меняется;
  - `EndScript` требует `obvScripts > 0` и уменьшает счётчик;
  - то же для модификаций;
  - `m = NIL` в протокол не входит: это трап 20 каркаса.

  `Stores.Reader/Writer` выражены через настоящее поле `rider-`: `ConnectTo(f)` гарантирует
  `(rider # NIL) = (f # NIL)`, а `Read*`/`Write*`/`SetPos`/`Pos`/`TurnIntoAlien` требуют `rider # NIL`.
- `scripts/bbfw/instrument.py SRC DST` делает копию клиента. В каждой процедуре, которая сама зовёт
  `Begin*` на простом обозначении `E`, перед первым `Begin` на `E` сохраняется `E.obvScripts`/`E.obvMods`.
  Перед каждым `RETURN` и перед `END` процедуры стоит проверка
  `ASSERT(~obvF OR (E = NIL) OR (E.obvX = obvK), 151..154)`
  (151/152 — скрипт/модификация `Models`, 153/154 — `Views`). Номера строк не меняются: вставки идут
  в те же строки.
- `scripts/bbfw/run.sh` прогоняет копии командой
  `bin/obv verify --dialect cp --safety --keep-going --query-budget 4000 --work-budget 40` с заглушками
  прогона `active_bb` (`scripts/sweep`, набор `gen`) и спецификацией. `scripts/bbfw/report.py`
  отбирает обязательства протокола (`.work/bbfw/typestate.tsv`).

**Почему не слой `.ann`.** Каждый пробел ниже проверен на пробнике:

1. Спецификация клиента не может назвать импортную переменную. `ensures: Models.scripts =
   old(Models.scripts)` в `.ann` и в `F.Ensures` даёт `unknown identifier 'Models'`. Поэтому
   проверка на выходе записана кодом (`ASSERT`), его верификатор читает.
2. Контракт заглушки не может назвать переменную модуля заглушки (`unknown identifier
   'obvScripts' ... dropped`). Поэтому счётчики — поля объекта, а не глобальные.
3. В `.ann` нет призрачных переменных и полей импортного типа (`ghost field` — только для своих
   типов). Контракты методов (`procedure T.m`) слой в `.def` не переносит, а протокол
   `Reader`/`Writer` — это методы. Итог: спецификация записана как правка заглушек, а не как `.ann`.

## Где модель грубее каркаса (известные пробелы спецификации)

- Счётчик ведётся на объект, а в каркасе стек — на домен. Не ловятся:
  - перекрёст «`BeginModification(A)`; `BeginScript(A)`; `EndModification(A)`» (трап 22);
  - несовпадение `type` у пары модификаций (трап 21);
  - пара на разных моделях одного домена.

  Последнее законно, если `script` тот же (`Dev/Analyzer.ProcessModule`: `EndScript(source.Base(), ...)`).
- Рамки (главный источник артефактов):
  - заглушка с `modifies: m^.obvScripts` у клиента огрубляется до всей кучи;
  - вызов метода по контракту хавочит всю кучу (formal-module.md, раздел 11);
  - процедура заглушки без контракта хавочит кучу с пометкой «over-approximation».

  Поэтому после любого вызова между `Begin` и `End` счётчик неизвестен. Результат — FAIL (вызов метода
  с контрактом) или UNKNOWN (заглушка без контракта) на `End*` и на проверке выхода. Каждый такой
  случай разобран вручную.
- Требование `ConnectTo` (`(f = NIL) OR (rider = NIL)`) **включено на этапе 2**: локальные указатели CP теперь `NIL`
  (ограничение движка снято), локальные читатели его доказывают.
- `Internalize`/`Externalize` (и `Internalize2`/`Externalize2`) проверяются с этапа 2: у каждой такой заглушки-метода
  любого модуля `requires`/`ensures: rd.rider # NIL`, переопределение у клиента берёт контракт ближайшего импортного предка
  (formal-module.md, раздел 11); `Views.ReadView/WriteView/ReadFont/WriteFont` — то же. Свои помощники с `VAR rd`
  без контракта (`TextModels.ReadAttr/WriteAttr/WriteAttributes`) по-прежнему FAIL: им контракт не написать (active_bb только для чтения).
- Жизненный цикл `Views.Frame` (открыт/закрыт) выражен на этапе 5 (`docs/findings/bbfw_stores.md`, поле `obvOpen`); ниже — состояние до него. Кадры создаёт и закрывает сам каркас
  (`Views`/`Windows`/`Containers`, `Ports.Frame.ConnectTo`); клиенты `Text`/`Std`/`Form`/`Dev` получают
  кадр параметром `Restore`/`HandleCtrlMsg` и не меняют его состояние. Клиентов протокола в этих каталогах нет.
- `Begin` на выражении с вызовом (`Views.BeginScript(c.ThisView(), ...)`, `Dev/Cmds`) проверкой
  выхода не снабжается (`skip` в `.keys`): требование `End` проверяется, баланс на выходе — нет.

## Замер

### Этап 2, рамка поля только для чтения (2026-12-26)

Правило (ядро, `ObvStubs.initFields`, `ObvVc.InitSpared`): поле `f-` записи модуля M другие модули не пишут
(компилятор), а код M — только при инициализации объекта. Заглушка M объявляет это аннотацией
`(*@ init field T.f: W1, W2 *)` (доверие, как `ghost field`): Wi — процедуры и методы, которые пишут f
(`InitView2`, `InitView` — `Containers.Controller.InitView` зовёт `InitView2`). Вызов чужого кода (заглушка без
контракта, метод по контракту, процедура M, не входящая в Wi) карту поля не хавочит; хавочат: вызов Wi (по имени
процедуры или метода), контракт, называющий f, вызов процедурной переменной и рамка цикла с ней (вызываемое
неизвестно; при пустом списке Wi — тоже щадятся). Поле без аннотации и поле своего типа — как раньше. Аннотация на
поле не `f-` или не своего типа — ошибка заглушки. Почему доверие: `InitView2` экспортирован и достижим обратным
вызовом, звучность держится на протоколе каркаса «контроллер инициализируют один раз, до публикации». Тест
`tests/typestate/engine/TsReadOnly.cp` (заглушка `TsCtl.def`): `Stub`, `Method`, `Loop`, `OwnModule` доказаны,
`Writer`/`LoopWriter` (`InitView2`), `Hook` (процедурная переменная), `View` (поле без аннотации) — FAIL.

`specstubs.py`: `init field Controller.form/view` у `FormControllers`, `Controller.text/view` у `TextControllers`.
Перезамер затронутых модулей (`Form/Cmds`, `Text/Cmds`; остальные этих полей не читают): доказаны `Form/Cmds.Move`
(2 FAIL), `InsertAround`, `Text/Cmds.InsertParagraph`, `InsertRuler` (по 2 UNKNOWN). Итог протокола —
**12 FAIL / 24 UNKNOWN** (было 14 / 30). Из 19 мест класса «путь в куче» правило снимает 8. Остальные 11 —
не его случай: поле своего типа в модуле-владельце (`Form/Controllers` — 5, `Text/Controllers.DoEdit` — 2: там
`InitView2` свой, обратный вызов до него доходит), `Std/Cmds.SetLayout` (2: `layout*` — своя глобальная,
экспортированная для записи), `Form/Cmds.ForceToGrid` (2: свой помощник `Selection` зовёт чужой код, его рамка —
вся куча; рамку помощника по полям `init` не считаем).

### Этап 2 (2026-12-25)

Изменения спецификации (`specstubs.py`) и ядра:
- счётчики — призрачные поля заглушки: `(*@ ghost field Model.obvScripts: spec *)`, `obvMods`, то же у `View`
  (typestate.md 4.1): чужой код, чей контракт их не называет, их не хавочит;
- `Reader/Writer.ConnectTo` требует `(f = NIL) OR (rider = NIL)` (трап 20 каркаса);
- `Internalize/Externalize(2)` всех заглушек и `Views.Read/WriteView/Font` требуют и гарантируют подключённый читатель;
- ядро (`ObvSema.ComputeEffects`, `ObvVc`): (а) приёмник-указатель и прочие параметры-значения вызова метода по
  контракту не считаются записанными (раньше `text.Delete(...)` «писал» глобальную `text`); (б) обратный вызов из чужого
  кода хавочит только свои глобальные, которые пишет код, доступный чужому (экспорт, методы, процедуры-значения,
  транзитивно; не процедуры только тела модуля вроде `Init`) — `ModuleInfo.callbackGlobals`. Тест
  `tests/typestate/engine/TsCallback.cp` (ворота `typestate-engine`): `Clear` доказан, `ClearOther` (переменную пишет
  экспортированная `SetOther`) — FAIL.

Прогон: `--work-budget 40`, 23 модуля, все проверены (`Std/Windows`, `Text/Controllers`, `Std/Documents` — с
`--module-work-budget 900` после тайм-аута 3000 с). Подробности — `docs/findings/bbfw_typestate.tsv`.

| | этап 1 | этап 2 |
|---|---|---|
| обязательств протокола FAIL / UNKNOWN | 49 / 37 (18 модулей при `--work-budget 40`: 38 / 35) | **14 / 30** |
| из них «метод по контракту» | 18 FAIL | 10 FAIL |
| «читатель от вызывающего» | 31 FAIL + 7 UNKNOWN | 4 FAIL + 7 UNKNOWN |
| процедур с проверкой выхода | | 39; доказаны 10, бюджет/`SKIPPED` 14 |
| **настоящих ошибок** | 0 | **0** |

Разбор 44 оставшихся (каждое место просмотрено вручную):

| класс | FAIL | UNKNOWN | что это |
|---|---|---|---|
| рамка: путь в куче, метод по контракту | 10 | — | объект пары — поле кучи (`c.form`, `c.text`, `layout.doc`), между `Begin` и `End` вызов метода (`c.form.Resize/Delete/Move`, `c.text.Delete/Insert`, `layout.doc.SetRect`, `wr.WriteView`). Счётчик теперь цел, но чужой код вправе переписать само поле `c.form` (обратный вызов), и `End` в модели идёт на другой объект. Каркас поле контроллера после `ConnectTo` не меняет. `Form/Cmds.Move`, `Form/Controllers.DeleteSelection/MoveRelativeLocalSel/Drop`, `Std/Cmds.SetLayout`, `Text/Controllers.DoEdit` |
| рамка: путь в куче, заглушка без контракта | — | 9 | то же через `FormControllers.Focus`, `FormViews.RoundToGrid`, `Controllers.Forward`: `Form/Cmds.ForceToGrid/InsertAround`, `Form/Controllers.CopyLocalSelection`, `Text/Cmds.InsertParagraph/InsertRuler` |
| чистота функции | — | 2 | `Dev/Cmds.SetDefaultButton/SetCancelButton`: `Begin(c.ThisView())` и `End(c.ThisView())` — два вызова |
| бюджет | — | 12 | `work budget exhausted` / бюджет модуля (`Form/Cmds.SortViews`, `Form/Controllers`, `Std/Links.CreateTarget`, `Std/Documents.DocCopyOf/SetView`) |
| читатель: цикл/бюджет | — | 7 | `Std/TabViews.View_Internalize/Externalize`: абстракция цикла и бюджет после `Views.Do` |
| свой помощник без контракта | 4 | — | `TextModels.ReadAttr/WriteAttr/WriteAttributes(VAR rd/wr)`: зовутся только из `StdModel.Internalize/Externalize` с подключённым читателем |

Ручной разбор классов «рамка»: поле `form`/`text` контроллера пишет только `ConnectTo`/`InitModel` каркаса, ни один
вызов между `Begin` и `End` его не меняет; `End` на всех путях без трапа — на том же объекте и ровно один раз.
Минимального воспроизведения ошибки нет: ошибок не найдено. Сделать эти места доказуемыми можно только ещё одним
правилом рамки (экспорт только для чтения `form-` пишет лишь свой модуль, а он не зовётся обратно) или снимком
объекта в инструментовке — в `instrument.py` не сделано, чтобы `End` проверялся на том же выражении, что в коде.

### Этап 1


В прогон вошли 22 модуля:
- 20 клиентов `Begin*`/`End*` (52 вызова `Begin*`);
- `Std/Coder` и `Dev/Packer` — сами подключают `Stores.Reader/Writer`. `Std/Documents` подключает тоже,
  но он уже в первой двадцатке.

Режим проверки и бюджеты — `--work-budget 40`, без бюджета на модуль. Каждый модуль проверялся целиком,
иначе бюджет модуля съедали чужие процедуры, а нужные уходили в `SKIPPED`. Внешний тайм-аут 3000 с;
`Std/Windows` и `Text/Controllers` после тайм-аута повторены с `--module-work-budget 900`.
Подробности — в `docs/findings/bbfw_typestate.tsv`: все обязательства протокола с классом и причиной.

| | |
|---|---|
| модулей проверено | 21 из 22 (`Std/Documents` — тайм-аут 3000 с; его 3 пары разобраны вручную) |
| все обязательства этих модулей | 9131 proved / 1640 failed / 4278 unknown |
| места обязательств протокола | 44 проверки выхода, 47 вызовов `End*`, 379 вызовов методов `Stores.Reader/Writer` |
| процедур с проверкой выхода | 37 (+3 в `Std/Documents`, +2 с `Begin` на `c.ThisView()`, без проверки выхода) |
| из них дошли до проверки | 21 |
| ушли в `SKIPPED` | 16: бюджет — 11, `argument type` — 3, `must be INTEGER` (сцепление строк) — 2. Ограничения верификатора, не протокола |
| обязательств протокола FAIL / UNKNOWN | **49 / 37** |
| **настоящих ошибок** | **0** |

Разбор 86 FAIL/UNKNOWN протокола (первый проход — `report.py`, затем каждый просмотрен вручную):

| класс | FAIL | UNKNOWN | что это |
|---|---|---|---|
| рамка: вызов метода по контракту | 18 | — | между `Begin` и `End` (или после `End`, до выхода) есть вызов метода: `text.Delete`, `c.form.Resize`, `c.form.Delete`, `wr.WriteView`, `c.SetSelection`. Вызов хавочит всю кучу вместе со счётчиком (раздел 11). Пары: `Text/Controllers.DoEdit`, `Std/Log.Clear`, `Std/Cmds.SetLayout`, `Dev/Markers.Insert`, `UnmarkWithCareToCaret`, `Form/Cmds.Move`, `Form/Controllers.DeleteSelection`, `MoveRelativeLocalSel`, `Drop` |
| рамка: заглушка без контракта | — | 24 | то же через процедуру заглушки без контракта (`Views.Do`, `DevMarkers.Insert`, `Controllers.Forward`, `TextControllers.SetCaret` и т. п.), пометка «over-approximation». Пары: `Dev/CPM.InsertMarks`, `Dev/Markers.ToggleCurrent`, `Dev/Dependencies.ArrangeClick`, `Dev/Cmds.SetDefaultButton/SetCancelButton`, `Form/Cmds.ForceToGrid/InsertAround`, `Form/Controllers.CopyLocalSelection`, `Std/Folds.Flip`, `Std/Links.Reveal`, `Text/Cmds.InsertParagraph/InsertRuler` |
| бюджет внутри процедуры | — | 5 | `work budget exhausted` на этом обязательстве (`Form/Cmds.SortViews`, `Form/Controllers`) |
| прочее | — | 1 | `Std/Folds.Insert`: `EndScript` UNKNOWN (`smt`), между парой — `w.WriteView`, `InsertionAttr` (рамка) |
| читатель от вызывающего | 31 | 7 | первый `Read*`/`Write*` в `Internalize`/`Externalize` и в их помощниках с `VAR rd: Stores.Reader` (`TextModels.ReadAttr/WriteAttr/WriteAttributes`): читатель подключил каркас (контракт базы не наследуется) |

В каждой паре классов «рамка» ручной разбор подтверждает: на всех путях без трапа `End` вызывается на
том же объекте и ровно один раз.

Доказанного баланса на клиентах нет: ни одна процедура с вызовами между `Begin` и `End` не проходит
без правила рамки призрачного поля (предложение 4). В уменьшенном тесте пары без промежуточных вызовов
доказываются, а ранний выход ловится.

Протокол читателя у клиентов, которые подключают его сами, доказан:
- `Dev/Packer.AlreadyPacked`: `ConnectTo(f)` → `SetPos` → `ReadInt` → `ConnectTo(NIL)`;
- `Dev/Packer.PackExe`: `sw.ConnectTo(exe); sw.SetPos(...)` — процедура ушла в `SKIPPED` (`must be INTEGER`);
- `Std/Coder.DecodeView`: `rds.ConnectTo(f)` + `Views.ReadView`.

Чтения до `ConnectTo` нет.

Реальных ошибок для исправления не найдено, поэтому сообщений в основную сессию не было.
Мимоходом: в `Form/Controllers.StdController.Drop` у `EndScript` стоит комментарий `(* this line was
added *)` (снимок `DIA261123`). Это старое исправление ровно такой ошибки: скрипт вставки не
закрывался. Сейчас пара сбалансирована.

## Ручной разбор всех мест `Begin*` (52 вызова, 20 модулей)

- Ни одного `RETURN`, `EXIT` или `HALT` между `Begin*` и парным `End*`. Проверено по тексту каждой
  процедуры и по выводу `instrument.py`: проверка выхода перед `RETURN` нигде не стоит внутри пары.
- Условные пары симметричны:
  - `Text/Controllers.DoEdit`: `IF cluster THEN Begin` … `IF cluster THEN End`, `cluster` между ними
    не меняется;
  - `Std/Folds.FlipNested`, `ExpandFolds`, `CollapseFolds`: `Begin` в обеих ветвях, `End` после.
- `Std/TabViews.BeginChanges/EndChanges` — пара разнесена по процедурам намеренно. Но это свой
  счётчик `tv.scriptLevel` с `ASSERT` и `TrapCleaner`, а не протокол `Models`/`Views`.
- `Dev/Analyzer.ProcessModule`: `BeginScript(text)`, а `EndScript(source.Base())`. `text :=
  source.Base()` в начале, `Base` у читателя не меняется. Для каркаса важно лишь `s.script = script`,
  так что это не ошибка. Модель видит разные объекты: артефакт (чистота функции).

### Траповые пути (вне рамки проверки, но разобраны)

`ASSERT` внутри открытой пары оставляет её незакрытой:
- `Std/Documents.SetView`: `ASSERT(w > 0, 100)` внутри `BeginModification(notUndoable)`;
- `Text/Controllers.DoEdit`: `ASSERT(buf = NIL, 20)` внутри скрипта.

Каркас это чинит. `StdSequencer` запоминает `trapEra := Kernel.trapCount`, и каждый
`BeginScript/Do/EndScript/BeginModification/EndModification` начинается с `IF s.trapEra #
Kernel.trapCount THEN Reset(s) END` (`Std/Windows.cp` 1301–1441). `Reset` сбрасывает уровни,
висящий скрипт и **историю отмены**. После трапа в команде отмена прежних правок в этом окне
пропадает — это поведение каркаса, а не клиента. Сообщать как ошибку нечего.

## Чего не хватает `Formal`/`.ann` для typestate (предложения)

1. **Импортные переменные и функции в спецификациях клиента** (`ensures: L.x = old(L.x)`): сейчас
   `unknown identifier`. Это даёт «процедура оставляет протокол в том же состоянии» без
   инструментовки кода.
2. **Переменные модуля в контрактах заглушки** — для глобального состояния протокола (`Log`,
   один секвенсор).
3. **Призрачные поля импортного типа в слое** — `(*@ ghost field Models.Model.scripts: INTEGER *)`
   в `Models.ann` и перенос в `.def`. Плюс перенос контрактов методов (`procedure Reader.ReadInt`)
   из `.ann` в `.def`.
4. **Рамка призрачного поля** — без неё typestate через вызовы не работает. Правило: призрачное
   поле меняют только процедуры, у которых оно в `ensures`/`modifies`; остальные вызовы его не
   хавочат. Это верно, потому что настоящий код поле не видит. Сюда же — поле-точная рамка `modifies:
   m^.f` у клиента вместо всей кучи и `Modifies` у контрактов методов.
5. **Сахар состояния**:
   - `F.States`/`F.Transition` из 16.1 для перечислимых состояний;
   - для вложенных — счётчиковое состояние «скобки» `(*@ bracket Models.BeginScript/EndScript on m *)`.

   Скобка сама порождает счётчик, контракты и проверку баланса на каждом выходе (то, что сейчас
   делает `instrument.py`), а при стековой модели — и совпадение `(store, type)` пары.
6. **Наследование контракта базы для переопределений импортных методов**: принять `requires` базы
   на входе (`Store.Internalize: requires rd.rider # NIL`) и доказывать её `ensures`. Без этого
   протокол читателя в `Internalize`/`Externalize` не проверить.
7. **Нулевая инициализация указателей в локальных CP** (и указательных полей локальных записей).
   Тогда в спецификацию возвращается требование `ConnectTo` (`rider = NIL`).
8. **Строковая константа в параметр-значение именованного типа-массива** (`Stores.OpName`):
   сейчас `SKIPPED ... argument type`. `specstubs.py` обходит это открытым массивом.

## Тест ворот

Раздел `bbfw-typestate` в `scripts/gate.sh`, без `active_bb`:
- `tests/bbfw/gen/` — уменьшенные заглушки в формате `stubgen`;
- `specstubs.py` → `tests/golden/bbfw/spec/`;
- `instrument.py tests/bbfw/BbfwClient.cp` → `tests/golden/bbfw/BbfwClient.cp` (+ `.keys`);
- `verify --safety` → `tests/golden/bbfw/BbfwClient.txt`: **46 proved, 8 failed, 0 unknown**.

Доказаны `Balanced`, `Nested`, `BranchBegin`, `CallInside`, `ReadConnected`, `WriteConnected` (с требованием `ConnectTo`).

FAIL:
- `EarlyReturn` (151), `ViewEarly` (153), `OneBranchEnd` (152);
- `LoneEnd` (требование `EndScript`);
- `OtherModel` (требование и 151);
- `ReadUnconnected`, `ReadAfterClose` (требование `ReadInt`).

`CallInside` (вызов `Models.Do` между `Begin` и `End`) с этапа 2 доказан: счётчик — призрачное поле заглушки.

## Воспроизвести

```
scripts/sweep/sweep.sh snapshot list stubs      # или GEN= готовый набор gen
ACTIVE_BB=/path/to/active_bb GEN=.work/sweep/gen scripts/bbfw/run.sh
```

Результаты: `.work/bbfw/runs.tsv`, `out/<модуль>.txt` (полный вывод), `out/<модуль>.keys`
(инструментованные пары), `typestate.tsv` (обязательства протокола с причиной).
