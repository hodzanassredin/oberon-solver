# Typestate в `Formal`: пилот на состояниях потока HTTP/2 (TASK.md 16.1)

Отчёт о пилоте ступени 1 (25.12.2026). Задача: описать диаграмму состояний потока RFC 9113, 5.1 средствами
`Formal`, которые уже есть, и проверить ими копию ядра `WebH2` из active_bb (`Web/ModActive/H2.cp`, сервер).

**Итог.** Модель записана без новых средств. Призрачное поле не понадобилось: состояние RFC — функция
абстракции над настоящими полями потока. Копия ядра даёт два FAIL, и оба — настоящие находки (раздел 3).
Первая подтверждена тестом на настоящем WebH2. Копия с исправлениями доказана целиком. Клиент, который шлёт
DATA в закрытый поток или после END_STREAM, получает FAIL. Найдены четыре ограничения верификатора (раздел 4).
Из них и выведен сахар (раздел 5).

## 1. Файлы

| Файл | Что | Итог |
|---|---|---|
| `tests/typestate/h2/TsH2Streams.cp` | верная копия ядра состояний WebH2 и клиент `ClientRespond`/`ClientTunnel` | 2 FAIL (находки) |
| `tests/typestate/h2/TsH2Fixed.cp` | то же с двумя исправлениями | PROVED |
| `tests/typestate/h2/TsH2ClientBad.cp` | `TsH2Fixed`, клиент шлёт DATA после `Finish` и после `EndOutput` | 2 FAIL (`precondition #2 of SendData`) |

Ворота: раздел `typestate` в `scripts/gate.sh`, эталоны — `tests/golden/typestate/*.json`.

## 2. Модель

Сохранены поля и ветви, от которых зависит состояние потока:
- поля: `Pipe.state` (`stOpen`/`stRemoteClosed`), `dead`, `ended`, `phase`, `cut`/`tunnel`/`stream`;
- кольцо сброшенных потоков `rs`/`rsNext`;
- процедуры: `SendRst`, `WasReset`, `Release`, `Drop`, `StreamError`, `Finish`, `EndOutput`, `Complete`, `Open`,
  `Trailers`, `BlockDone`, `OnData`, шаг `Write`.

Что отброшено и чем заменено:
- байты кадров и HPACK: `Send` ничего не пишет;
- окна, приоритеты, буферы тела, виртуальное соединение;
- результаты разбора (Synth, TrailerOk, сверка длины) стали булевыми параметрами;
- `Find`/`Unlist`: вместо них параметр `p` обработчика с предусловием «NIL или живой поток с этим номером». Это
  инвариант WebH2: `Release` ставит `dead` и вынимает поток из списка вместе.

Поправки формы, поведение не меняется:
- поля `Session` стали переменными модуля (сессия одна) — из-за рамки кучи, раздел 4;
- `FOR … RETURN TRUE` в `WasReset` и `RETURN` в цикле `Write` заменены выходом по условию;
- обнуление в `NEW` записано явно.

Спецификация — четыре функции `Formal.Pure`:

```pascal
PROCEDURE Rfc* (dead: BOOLEAN; state: INTEGER; ended: BOOLEAN; phase: INTEGER): INTEGER;
BEGIN
  IF F.check THEN F.Pure END;
  IF dead THEN RETURN closed
  ELSIF (state = stOpen) & ~ended & (phase # pDone) THEN RETURN open
  ELSIF state = stOpen THEN RETURN hcLocal
  ELSIF ~ended & (phase # pDone) THEN RETURN hcRemote
  ELSE RETURN closed
  END
END Rfc;
(* Edge(a, b) — ребро диаграммы 5.1; CanSend(r) = open|hcRemote; CanRecv(r) = open|hcLocal *)
```

Как контракты привязаны к операциям:
- отправка HEADERS и DATA — `Requires(CanSend(Rfc(…)))`;
- приём DATA (`Accept`) и END_STREAM (`Complete`) — `Requires(CanRecv(…))`;
- `Complete` и `EndOutput` — `Ensures(Edge(F.OldInt(Rfc(…)), Rfc(…)))`;
- `Release`, `Drop`, `Finish` — `Ensures(Rfc(…) = closed)`;
- `SendRst` — номер не idle: `0 < sid <= lastId`.

Состояние idle — поток, которого ещё нет (номер больше `lastId`). Состояний reserved нет: сервер не шлёт
PUSH_PROMISE.

## 3. Находки в WebH2

1. **HEADERS после нашего RST_STREAM рвёт соединение.**
   - Где: `Session.BlockDone`, ветка `ELSIF sid <= s.lastId THEN s.ConnError(eStreamClosed)`. Проверки
     `WasReset` в ней нет, хотя `OnData` её делает.
   - Требование RFC 9113, 5.1: «An endpoint MUST ignore frames that it receives on closed streams after it has
     sent a RST_STREAM frame».
   - В модели: FAIL `precondition #1 of ClosedStreamError` (`~InRs(rs, sid, 0)`).
   - Подтверждено на настоящем WebH2. Отдельная копия active_bb (`tools/worktree.sh`, active_bb не менялся),
     тест `Web_devH2.TestTsTrailersAfterRst`, ядро active:
     - POST без END_STREAM, затем WINDOW_UPDATE 0 — сервер шлёт RST;
     - клиент присылает trailers;
     - итог: GOAWAY(STREAM_CLOSED), следующий запрос не обслужен.
   - Исправление в одну строку: `IF ~s.WasReset(sid) THEN s.ConnError(eStreamClosed) END`.
2. **Второй ответ 431.**
   - Где: `Trailers`, ветка «заключительные поля больше hdrList». Она зовёт `QuickReply(p.id, 431)`, а у
     потокового запроса (`p.stream`) обработчик мог уже начать ответ (`phase # pHead`). Тогда уходит второй
     HEADERS ответа, что нарушает RFC 9113, 8.1.
   - В модели: FAIL `precondition #2 of QuickReply` (`phase = pHead`).
   - Это правило оформления сообщения, а не диаграммы 5.1. Нашлось потому, что typestate «ответ начат» лёг в ту
     же рамку. Тестом не подтверждено.

Обе правки сделаны в `TsH2Fixed.cp`. В active_bb обе находки исправлены: main-obx b64449ae (`BlockDone` проверяет `WasReset`; в `Trailers` 431 заменён на RST, если ответ уже начат), тесты `Web_devH2.TestTrailersAfterRst`, `Web_devH2Up.TestBigTrailersAfterReply`. Копия ядра в `TsH2Streams.cp` оставлена в прежнем виде, как образец «верификация находит ошибку».

## 4. Ограничения верификатора, найденные пилотом

1. **Рамка кучи не делится по полям.** Запись `s.rs[...]` в `SendRst` стирает всё, что было известно о
   `p.dead`/`p.state`. Это видно в `Formal.Modifies`: «на деле — вся куча». Typestate объекта в куче требует
   рамки по полям, хотя бы по типу записи: запись в `Session` не трогает `Pipe`. Обход в пилоте — поля сессии
   стали переменными модуля. Без него каждая операция должна повторять в `Ensures` всё состояние потока: так
   пришлось сделать с `p.id = old(p.id) & p.dead` у `Release`.
2. **У `Pure`-функции нет указательных параметров.** Нельзя написать `Rfc(p)`, пишем
   `Rfc(p.dead, p.state, p.ended, p.phase)` — четыре поля в каждом контракте.
3. **Контракты над полями и переменными модуля и `Pure`-функции не переносятся в заглушку.** stubgen пишет
   «not carried». Поэтому клиент typestate из другого модуля не проверяется, и клиенты лежат в том же модуле.
   Для протоколов между модулями (16.2) это главное препятствие.
4. **`RETURN` внутри цикла с `Formal.Decreases`.** Мера проверяется и на пути `RETURN`, и выходит FAIL «loop
   variant decreases». Это видно на `WasReset` в исходной форме. Похоже на ошибку `ObvVc`, задача для владельца
   движка.

**Сделано в движке (TASK.md 16.6, 2026-12-25):** (1) рамки кучи по полям и призрачные поля заглушек
(formal-module.md, раздел 12); `tests/typestate/h2/TsH2Session.cp` — копия `TsH2Streams` с полями сессии
обратно в записи `Session` в куче: те же 2 FAIL, без обхода; (4) мера цикла не проверяется на пути
досрочного `RETURN`/`EXIT`, а `FOR` с выходом сохраняет свои `Invariant`/`Decreases`
(`tests/typestate/engine/TsLoopReturn.cp`). Попутно: локальные указатели CP начинаются с `NIL`,
переопределение импортного метода берёт контракт базы, `s$` в параметр именованного массива `CHAR`
принимается. Пункты (2) и (3) остаются. У `WasReset` в исходной форме (`FOR` с `RETURN TRUE`) мера больше
не даёт FAIL, но постусловие через рекурсивную `InRs` на пути `RETURN` не доказывается — нужно раскрытие
`InRs` в точке `i`, это ограничение функций спецификаций, а не цикла.

Задачи для движка: (1) рамки по полям или по типу записи; (2) `Pure` с параметром-указателем (чтение полей —
функция от кучи); (3) перенос `Pure` и контрактов над экспортными полями только для чтения в `.def`; (4) мера
цикла на пути `RETURN`.

## 5. Сахар `F.States` / `F.Transition`

**Сделано (2026-12-25):** `docs/discussion/state-machines.md`, раздел 1 — `F.States`/`F.Transition` в политике модуля,
`F.In`/`F.To` в контракте; состояния — целые константы модуля, машина выражения — по префиксу `"M:"`, по имени функции
абстракции или единственная. Автоматической проверки ребра у каждой процедуры, пишущей поля, пока нет.

Сейчас, на примере `Complete`:

```pascal
PROCEDURE Rfc (dead: BOOLEAN; state: INTEGER; ended: BOOLEAN; phase: INTEGER): INTEGER;  (* 10 строк *)
PROCEDURE Edge (a, b: INTEGER): BOOLEAN;                                                 (* 10 строк *)
PROCEDURE CanRecv (r: INTEGER): BOOLEAN; …

PROCEDURE Complete (p: Pipe; bodyOk: BOOLEAN);
BEGIN
  IF F.check THEN
    F.Requires(CanRecv(Rfc(p.dead, p.state, p.ended, p.phase)));
    F.Ensures(Edge(F.OldInt(Rfc(p.dead, p.state, p.ended, p.phase)), Rfc(p.dead, p.state, p.ended, p.phase)));
    F.Ensures(~CanRecv(Rfc(p.dead, p.state, p.ended, p.phase)))
  END;
  …
```

Предлагаемая форма. Это только вызовы процедур `Formal`, синтаксис языка не расширяется:

```pascal
PROCEDURE PipeState (p: Pipe): INTEGER;          (* функция абстракции: Pure с указателем (п. 4.2) *)
BEGIN
  IF F.check THEN F.Pure; F.States("Pipe", "idle open hcLocal hcRemote closed") END;
  …
END PipeState;

BEGIN  (* политика модуля *)
  IF F.check THEN
    F.Transition("Pipe", "idle -> open | hcRemote | closed");
    F.Transition("Pipe", "open -> hcLocal | hcRemote | closed");
    F.Transition("Pipe", "hcLocal | hcRemote -> closed")
  END
END TsH2Streams.

PROCEDURE Complete (p: Pipe; bodyOk: BOOLEAN);
BEGIN
  IF F.check THEN F.In(p, "open hcLocal"); F.To(p, "hcRemote closed") END;
  …
```

Что делает верификатор:
- `F.States` объявляет функцию абстракции типа и имена состояний (константы);
- `F.Transition` порождает `Edge`;
- `F.In(p, S)` — это `Requires(PipeState(p) IN S)`;
- `F.To(p, S)` — это `Ensures(PipeState(p) IN S)` и `Ensures(Edge(old(PipeState(p)), PipeState(p)))`;
- у каждой процедуры, которая пишет поля `Pipe`, автоматически проверяется `Edge(old, new)`, даже без `F.To`.
  Без этого переход в обход диаграммы ловится только там, где есть контракт.

Функция абстракции над настоящими полями, а не призрачное поле, — главный вывод пилота. В WebH2 состояние
уже закодировано в коде (`state`, `dead`, `ended`, `phase`). Отдельное призрачное поле пришлось бы
синхронизировать с ними руками в каждой точке. Функция абстракции доказывает, что код сам ведёт себя как
автомат. Это уточнение (IronFleet, 16.4) на уровне одного объекта.
