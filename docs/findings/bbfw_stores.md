# Хранилища и кадры каркаса BlackBox (TASK.md 16.6, этап 5)

Код каркаса — active_bb `main-obx` (`49cdde68`), только чтение. Раздел ворот `bbfw-stores`.

**Итог:** `Internalize(Externalize(a)) = a` доказано для копии `TextModels.Attributes` при латинице в имени
шрифта; **найдена ошибка каркаса** — имя шрифта с символом выше `0FFX` портится при записи. Протокол
`Views.Frame` записан в спецификацию заглушек и проверен на 16 клиентах (замер ниже).

## `Internalize(Externalize(a)) = a` (`tests/bbfw/store/BbfwStore.cp`)

Копии `TextModels.Attributes.Externalize/Internalize` (`Text/Mod/Models.cp` 331–369), `Stores.Writer.WriteXString`,
`Stores.Reader.ReadXString`; `Fonts.dir.This` — конструктор, хранящий аргументы; `Store.Internalize^` и
`Stores.Report` убраны.

**Призрачная абстракция файла.** Поток — ячейки `INTEGER`, по одной на вызов `Write*`. Раскладка байтов — дело
каркаса; важно, что каждая запись сохраняет от аргумента:

| запись | сохраняет | по коду `Stores.cp` |
|---|---|---|
| `WriteInt`, `WriteVersion` | значение | 4 байта |
| `WriteXInt` | `SHORT(x)`: 16 бит со знаком | 1028–1040 |
| `WriteXChar` | `SHORT(ch)`: младший байт | 991–995 |
| `WriteSet` | множество (своя ячейка: в SMT нет `SET` ↔ `INTEGER`) | |

Имя шрифта уменьшено до одного символа и `0X` (`faceLen = 2`), циклы строк раскрыты (`--unroll 4`).

| процедура | итог |
|---|---|
| `RoundTrip` (имя шрифта `<= 0FFX`, `weight` в `SHORTINT`) | `color`, `offset`, `size`, `style`, `weight`, имя — доказано |
| `RoundTripWide` (имя без ограничения) | FAIL — находка |

Остальные FAIL/UNKNOWN файла (355 proved / 7 FAIL / 8 UNKNOWN) — артефакты: 5 FAIL тел `WriteXString`/`ReadXString`
при произвольной строке и потоке (незавершённая строка, граница потока); 1 FAIL `Internalize`: `ReadXString` выходит
за массив, если в файле нет `0X` в пределах имени — корректность формата файла (каркас тоже доверяет формату:
испорченный файл даёт трап индекса, а не `cancelled`); 8 UNKNOWN «loop termination» циклов строк.

## Находка: имя шрифта с символами выше `0FFX` не переживает сохранение

`TextModels.Attributes.Externalize` (`Text/Mod/Models.cp` 367) и `Views.WriteFont` (`System/Mod/Views.cp` 1387) пишут
имя шрифта `wr.WriteXString(f.typeface)`. `WriteXString` пишет каждый символ через `WriteXChar`: `c := SHORT(x)` —
младший байт. Имя шрифта на Windows приходит широким (`Win/Mod64/Fonts.cp` 387: `info.typeface :=
elf.elfLogFont.lfFaceName$`), и в локализованной системе семейство может называться не латиницей (японская Windows:
«ＭＳ ゴシック»; шрифт с кириллическим именем семейства). Воспроизведение:

1. выбрать для текста шрифт с именем, где есть символ `> 0FFX`;
2. сохранить документ, открыть заново;
3. `ReadXString` читает обрезанные байты — `Fonts.dir.This` получает другое имя, шрифт становится чужим
   («#System:AlienFont», `Text/Mod/Models.cp` 346), текст — шрифтом по умолчанию.

Машинно: `BbfwStore.RoundTripWide` — FAIL. Для `StdLinks` та же беда уже исправлена версией формата
(`Target.Externalize`: `HasWideChars` → версия 1, `WriteString`, `Std/Mod/Links.cp` 601–612). Правка (в `fixes`): то
же для атрибутов и `Views.WriteFont` — новая версия (`maxAttrVersion = 1`) с `WriteString` при широких символах,
чтение по версии; старые файлы читаются как раньше.

## `Views.Frame` (спецификация заглушек, `scripts/bbfw/specstubs.py patch_frame`)

Состояние кадра в каркасе — скрытое поле `state` (`new`/`open`/`closed`, `System/Mod/Views.cp` 37–38, 85). В заглушке —
призрачное поле `obvOpen-` (`(*@ ghost field Frame.obvOpen: spec *)`, 1 — открыт):

- кадр, который каркас передаёт `View.Restore/RestoreMarks/HandleViewMsg/HandleCtrlMsg`, открыт и остаётся открытым
  (переопределения клиента наследуют контракт);
- процедуры `Views` с `ASSERT(f.state = open, 21)` — `RootOf`, `IsPrinterFrame`, `Broadcast{Model,View}Msg`,
  `ForwardCtrlMsg` (`f`), `InstallFrame`, `RemoveFrames`, `ThisFrame`, `FrameAt` (`host`) — требуют открытый кадр;
- `ThisFrame`, `FrameAt`, `RootOf` дают открытый кадр или `NIL`;
- `RemoveFrame(host, f)` закрывает `f` (`RootFrame` не закрывается, а затеняется — `Obscure`, кадр остаётся открытым).

Тест ворот `tests/bbfw/BbfwFrame.cp` (уменьшенные `tests/bbfw/gen/Views.def`, `Ports.def` → `tests/golden/bbfw/spec`):
доказаны `V_Restore` (контракт унаследован от `Views.View_Restore`), `Child`, `Forward`, `Root`, `RemoveOther`;
FAIL — `UseRemoved` (кадр после `RemoveFrame`), `Unknown` (кадр неизвестного состояния). Вывод `BbfwClient` с новой
спецификацией не изменился.

Пробел модели: `RemoveFrames(host, rect)` закрывает дочерние кадры в прямоугольнике, но какие — заглушка не знает;
кадр, полученный до вызова, остаётся «открытым» в модели. Клиентов, которые так делают, в замере нет (ниже).

### Замер на клиентах

Клиенты кадровых процедур `Views` в `Text/`, `Std/`, `Form/`, `Dev/` — 18 модулей, 148 вызовов; `StdCFrames` (8221
строк) и `FilesBrowser` не прогонялись. `run.sh` с `--work-budget 40`, тайм-аут 2400 с, 16 модулей
(`.work/bbfw-frame/runs.tsv`): 10 проверены, 6 — тайм-аут (`Std/Documents`, `Grids`, `TabFrames`, `Tables`, `Windows`,
`Text/Controllers`). Обязательства протокола кадра в 10 проверенных — **6 FAIL / 4 UNKNOWN, все артефакты, ошибок нет**:

| место | итог | класс |
|---|---|---|
| `Form/Controllers` 257 (`ThisFrame(f, ...)` в помощнике), 620 (`InSelection(f, ...)`, метод контроллера) | 2 FAIL | кадр от вызывающего: свой помощник / метод `Controller` без контракта; кадр приходит из `HandleCtrlMsg` (открыт) |
| `Std/Scrollbars` 272 (`RootOf(c)`), `Std/Scrollers` 109 (`InnerFrame`) | 2 FAIL + 2 сопутствующих (`NIL`) | то же |
| `Std/Scrollers` 291, 306 (`RootOf(host)` после `Scroll`) | 2 UNKNOWN | то же, через помощник без контракта |
| `Form/Views` 258 (`InstallFrame(f, ...)` в цикле `Restore`) | 1 UNKNOWN | абстракция цикла после `s.ReadView` |
| `Std/Menus` 1004 (`ThisFrame(Controllers.FocusFrame(), v)`) | 1 UNKNOWN | `Controllers.FocusFrame` без спецификации; предложение — `ensures: result = NIL OR result.obvOpen = 1` |

Прочие строки с кадровыми вызовами, попавшие в отбор (переполнения, `NIL` в `Scrollers` 117/540/543/707, охраны
`TabViews` 335/337), — не протокол кадра. Кадров после `RemoveFrame` клиенты не используют: из 148 вызовов
`RemoveFrame` нет ни одного в этих каталогах вне `Views`/`Windows`.

## Воспроизвести

```
bin/obv verify tests/bbfw/store/BbfwStore.cp --dialect cp --safety --keep-going --unroll 4   # 355 / 7 / 8
bin/obv verify tests/bbfw/BbfwFrame.cp --dialect cp --stubs tests/golden/bbfw/spec --safety --keep-going   # 20 / 2 / 0
ACTIVE_BB=/path/to/active_bb GEN=.work/sweep/gen OUT=.work/bbfw-frame WORK=40 scripts/bbfw/run.sh <клиенты>
```
