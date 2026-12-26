# Отмена и сообщения свойств каркаса BlackBox (TASK.md 16.6, этап 3)

Код каркаса — active_bb `main-obx` (`49cdde68`), только чтение. Проверяются **копии** процедур каркаса: тела `Do`,
`Undo`/`Redo`, обработчики сообщений перенесены дословно, уменьшены только типы (поля, которых тело не касается,
убраны) и вызовы уведомлений. Тесты самодостаточны (без active_bb), раздел ворот `bbfw-undo`.

**Итог:** `Do; Do` = тождество доказано для 9 операций четырёх модулей; `Undo; Redo` и `Redo; Undo` у копии
`StdSequencer` возвращают стеки, модель и уровень грязности при `modLevel > 0`; протокол свойств `StdLinks`
доказан. **Найдена одна настоящая ошибка каркаса** — грязность документа после отмены за точку сохранения (ниже).

## Находка: отмена за точку сохранения оставляет документ «чистым»

`StdSequencer` (`Std/Mod/Windows.cp` 1518–1545, то же в `System/Mod/Windows.cp` 739–766) ведёт грязность счётчиком
`modLevel`: `Dirty() = modLevel > 0`, правка `INC`, `Undo` — `IF s.modLevel > 0 THEN DEC(s.modLevel) END`,
`Redo` — `INC`, сохранение — `SetDirty(FALSE)`: `modLevel := 0`. Стек отмены при сохранении не очищается
(`StdCmds.param.clearSeqOnSave = FALSE` по умолчанию, `Std/Mod/Cmds.cp` 377, 1756).

Воспроизведение (руками, в любой версии с этим `StdSequencer`):

1. открыть документ, набрать символ — окно грязное (`modLevel = 1`);
2. `File → Save` — `modLevel = 0`, файл содержит символ;
3. `Edit → Undo` — символа в окне нет, но `DEC` насыщается: `modLevel = 0`, окно **чистое**;
4. закрыть окно — вопроса «сохранить?» нет (`StdCmds.GuardedClose`, `Std/Mod/Cmds.cp` 562: `IF w.seq.Dirty() ...`), отмена потеряна, файл
   остался с символом.

И обратное: после шага 3 `Edit → Redo` даёт `modLevel = 1` — окно, совпадающее с файлом, грязное.

Машинно: `tests/bbfw/undo/BbfwSeq.cp`, `UndoPastSave` (`SetDirty(FALSE); Undo; ASSERT(Dirty())` — FAIL) и
`RedoToSave` (`SetDirty(FALSE); Undo; Redo; ASSERT(~Dirty())` — FAIL). Правка (предложение, в `fixes`): счётчик
со знаком — `Undo` всегда `DEC`, `Dirty() = modLevel # 0`; `SetDirty(FALSE)` по-прежнему `modLevel := 0`.
Тогда `Undo; Redo` сохраняет `modLevel` без условия `modLevel > 0`. Грубая альтернатива — очищать стек при
сохранении (`clearSeqOnSave`). Строчка `StdCmds.UpdateAll` «not perfect: "undoable dirt"» показывает, что
неточность счётчика авторам известна в другом месте; этот случай там не назван.

## `Do; Do` = тождество (`tests/bbfw/undo/BbfwUndo.cp`)

Абстрактное состояние операции — поля модели, которые `Do` меняет, и состояние отмены в самой операции.
`XTwice` запоминает его в локальных, зовёт `op.Do; op.Do` и проверяет `ASSERT`. Вызов `op.Do` на статическом типе
без расширений идёт по телу, так что доказательство — о самом коде `Do`.

| операция | модуль | что меняет | итог |
|---|---|---|---|
| `ResizeViewOp`, `ReplaceViewOp` | `TextModels` | `ViewRef.w/h`, `ViewRef.view` | доказано |
| `ResizeOp`, `ReplaceViewOp` | `FormModels` | `StdContext.l/t/r/b`, `.view` | доказано |
| `SetRectOp`, `SetPageOp`, `ReplaceViewOp` | `StdDocuments` | `Model.r/b` (через ширину/высоту), поля страницы, `.view` | доказано |
| `ChangeAttrOp` (на `Link` и на `Target`) | `StdLinks` | `cmd`/`close`/`ident` по `valid` | доказано |
| `BadResizeOp` (сломанный двойник: старое состояние не запоминается) | — | | FAIL |

Допущения (доверены, записаны `F.Requires` у `Do`): поля операции не `NIL` (их ставит конструктор операции);
у `SetRectOp` — без переполнения (`l + w`); у `ChangeAttrOp` — вид `Link` или `Target` (так его создаёт
`DoChangeAttrOp`). Уведомления (`Models.Broadcast`, `Views.Update`, `Views.Domaincast`) — пустая `Notify`:
правило каркаса «сообщение об обновлении модель не меняет». Счётчик версий `TextModels.era` в абстрактное состояние
не входит: он только растёт.

Вне доказательства (не выражено призрачной моделью без последовательностей): `TextModels.EditOp` (вставка/удаление
куска текста, `Text/Mod/Models.cp` 908), `SetAttrOp` (обход отрезков), `FormModels.FormOp` (списки контекстов),
`StdFolds.FlipOp` (перестановка текста). `Script.Do` (`Std/Mod/Windows.cp` 1282) обращает список при каждом вызове —
`Do; Do` = тождество для скрипта сводится к телескопированию по списку; лемма по спискам не записана.

## `Undo; Redo` (`tests/bbfw/undo/BbfwSeq.cp`)

Копия `Undo`, `Redo`, `Push`, `Pop`, `Dirty`, `SetDirty`, процедуры `Do` (без `Reset` по `trapEra` и `Neutralize`).
Операция абстрагирована своим действием: `Do` меняет местами состояние модели `val` и состояние отмены `old` (то,
что доказано в `BbfwUndo` для каждой конкретной операции).

| процедура | итог |
|---|---|
| `UndoRedo` (верх `undo` видим и непрозрачен, `modLevel > 0`) | стеки, `e.next`, модель, `modLevel` — доказано |
| `RedoUndo` | то же — доказано |
| `UndoPastSave`, `RedoToSave` | FAIL — находка выше |

Остальные FAIL/UNKNOWN файла (все — артефакты): 12 FAIL тел `Push`/`Pop`/`Do`/`Undo`/`Redo` при произвольной куче
(инвариант секвенсора «у каждого элемента стека `op # NIL`, уровни ограничены» не записан: нужен предикат над
списком); 9 UNKNOWN «loop termination» (ацикличность стеков не выражена) и 1 UNKNOWN переполнения через абстракцию
цикла `Redo`.

## Протокол сообщений свойств (`tests/bbfw/undo/BbfwProps.cp`)

Копии `StdLinks.Link.HandlePropMsg` (ветви `PollMsg`/`SetMsg`), `PollProp`, `SetProp`, `DoChangeAttrOp`,
`ChangeAttrOp.Do`. Уменьшено: `Properties.Insert` дописывает в голову (настоящая сортирует по типу), `Views.Do`
выполняет операцию и запоминает её как последнюю (`StdSequencer.Do`), `GetLinkPair` — поле `pair`, `SetProp`
разбирает одно свойство (настоящая — список), `DoChangeAttrOp` не копирует строку.

| процедура | свойство | итог |
|---|---|---|
| `PollKeeps` | опрос не меняет вид и сообщает его состояние | доказано |
| `SetUndo` | установка — одной отменяемой операцией: отмена возвращает вид | доказано |
| `PollSet` | опрос → установка опрошенного значения → вид прежний | доказано |
| `SetDirectUndo` (сломанный двойник: запись в вид мимо операции) | | FAIL |

Мимоходом: `PollProp` кладёт в свойство **сам** массив вида (`p.cmd := v.cmd`), а не копию. Получатель свойства,
изменивший `p.cmd^`, изменит вид мимо отмены. В каркасе этого никто не делает (`StdLinks.InitDialog` копирует
строку), поэтому это не ошибка, а хрупкость.

Сообщения контроллера (`Controllers.PollOpsMsg`/`EditMsg`) отдельной моделью не проверены: опрос операций в
клиентах — запись флагов в само сообщение, как у `PollMsg` выше; протокол «опрос → правка» замыкается на
`Views.Do`/`Models.Do`, то есть на уже проверенные операции и секвенсор.

## Воспроизвести

```
bin/obv verify tests/bbfw/undo/BbfwUndo.cp --dialect cp --safety --keep-going   # 418 / 1 / 0
bin/obv verify tests/bbfw/undo/BbfwSeq.cp --dialect cp --safety --keep-going    # 264 / 14 / 10
bin/obv verify tests/bbfw/undo/BbfwProps.cp --dialect cp --safety --keep-going  # 437 / 1 / 0
```
