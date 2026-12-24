# Модуль `Formal`: внутренний DSL контрактов без расширения языка (пилот)

Материал для обсуждения и отчёт о пилоте (24.12.2026). Продолжение `language-extension.md` и
`type-system-extensions.md`: вместо нового синтаксиса — обычный модуль Component Pascal `Formal`. Контракт пишется
вызовами его процедур внутри `IF Formal.check THEN … END`. Компилятор BlackBox проверяет типы контракта как
обычный код. Константа `check` равна `FALSE`, поэтому блок — мёртвый код, и компилятор его не порождает.
Верификатор (`bin/obv verify --dialect cp`, модуль `ObvFormal`) читает эти блоки как контракты.

**Итог пилота.** Сортировка вставками (`examples/formal/SortPerm.cp`) доказана полностью: результат
упорядочен и является перестановкой входа. Это 33 обязательства, около 7 с; лемма доказана в Lean 4. Других
вспомогательных средств, кроме вызовов `Formal`, не понадобилось. Сломанные двойники не проходят. Компилятор
BlackBox принимает все модули. При `check = FALSE` размер кода такой же, как у копии без блоков (408 байт). При
`check = TRUE` контракты проверяются во время выполнения.

## 1. Модуль

`examples/formal/Formal.cp`. Комментарии сокращены, тела показаны полностью:

```pascal
MODULE Formal;
  CONST check* = FALSE;              (* TRUE — проверять контракты во время выполнения *)
  TYPE GInt* = INTEGER; GBool* = BOOLEAN;   (* призрачные переменные — для читателя *)
  VAR opaque: BOOLEAN;               (* в выражении было result/old: не проверять *)

  PROCEDURE Done (): BOOLEAN; VAR r: BOOLEAN; BEGIN r := ~opaque; opaque := FALSE; RETURN r END Done;

  PROCEDURE Requires* (c: BOOLEAN);  BEGIN IF Done() THEN ASSERT(c, 20) END END Requires;
  PROCEDURE Ensures* (c: BOOLEAN);   BEGIN IF Done() THEN ASSERT(c, 60) END END Ensures;
  PROCEDURE Invariant* (c: BOOLEAN); BEGIN IF Done() THEN ASSERT(c, 100) END END Invariant;
  PROCEDURE Decreases* (v: INTEGER); BEGIN ASSERT(v >= 0, 101) END Decreases;

  PROCEDURE Implies* (a, b: BOOLEAN): BOOLEAN; BEGIN RETURN ~a OR b END Implies;
  PROCEDURE AnyInt* (): INTEGER;     BEGIN RETURN 0 END AnyInt;       (* ∀ *)
  PROCEDURE ResultInt* (): INTEGER;  BEGIN opaque := TRUE; RETURN 0 END ResultInt;
  PROCEDURE ResultBool* (): BOOLEAN; BEGIN opaque := TRUE; RETURN FALSE END ResultBool;
  PROCEDURE OldInt* (x: INTEGER): INTEGER;  BEGIN opaque := TRUE; RETURN x END OldInt;
  PROCEDURE OldBool* (x: BOOLEAN): BOOLEAN; BEGIN opaque := TRUE; RETURN x END OldBool;

  PROCEDURE Pure*;  END Pure;        (* процедура — функция спецификаций *)
  PROCEDURE Lemma*; END Lemma;       (* процедура — лемма *)
  PROCEDURE Lean* (IN tactics: ARRAY OF CHAR); END Lean;   (* доказательство леммы *)
END Formal.
```

`Modifies` в модуль не вошёл. Рамку верификатор и так вычисляет сам, а заявлять её, ничего не проверяя,
было бы обманом.

## 2. Как выглядит модуль с контрактами

`examples/formal/SortPerm.cp`, сокращённо:

```pascal
MODULE FormalSortPerm;
  IMPORT Formal;
  CONST N* = 100;
  TYPE Vec* = ARRAY N OF INTEGER;

  PROCEDURE Ind (c: BOOLEAN): INTEGER;          (* функция спецификаций: 1, если c *)
  BEGIN
    IF Formal.check THEN Formal.Pure END;
    IF c THEN RETURN 1 ELSE RETURN 0 END
  END Ind;

  PROCEDURE Count (IN a: ARRAY OF INTEGER; v, i, n: INTEGER): INTEGER;   (* вхождения v в a[i..n-1] *)
  BEGIN
    IF Formal.check THEN Formal.Pure; Formal.Decreases(n - i) END;
    IF (i < 0) OR (i >= n) OR (n > LEN(a)) THEN RETURN 0
    ELSIF a[i] = v THEN RETURN 1 + Count(a, v, i + 1, n)
    ELSE RETURN Count(a, v, i + 1, n)
    END
  END Count;

  PROCEDURE CountUpd (IN a, b: ARRAY OF INTEGER; p, v, s, n: INTEGER);    (* лемма *)
    VAR k: Formal.GInt;
  BEGIN
    IF Formal.check THEN
      Formal.Lemma;
      k := Formal.AnyInt();
      Formal.Requires((LEN(a) = LEN(b)) & (0 <= s) & (s <= p) & (p < n) & (n <= LEN(a)));
      Formal.Requires(Formal.Implies((0 <= k) & (k < LEN(a)) & (k # p), b[k] = a[k]));
      Formal.Ensures(Count(b, v, s, n) = Count(a, v, s, n) - Ind(a[p] = v) + Ind(b[p] = v));
      Formal.Lean("intro a a_len b b_len p v s n hl h; ...")    (* несколько вызовов склеиваются *)
    END
  END CountUpd;

  PROCEDURE Sort* (VAR a: Vec; n: INTEGER);
    VAR i, j, t: INTEGER; a0, a1: Vec; k, v: Formal.GInt;
  BEGIN
    IF Formal.check THEN
      Formal.Requires((0 <= n) & (n <= N));
      k := Formal.AnyInt(); v := Formal.AnyInt();
      a0 := a                                    (* снимок входа *)
    END;
    i := 1;
    WHILE i < n DO
      IF Formal.check THEN
        Formal.Invariant((1 <= i) & ((i <= n) OR (n <= 1)));
        Formal.Invariant(Formal.Implies((0 <= k) & (k < i - 1), a[k] <= a[k + 1]));
        Formal.Invariant(Count(a, v, 0, n) = Count(a0, v, 0, n));
        Formal.Decreases(n - i)
      END;
      j := i;
      WHILE (j > 0) & (a[j - 1] > a[j]) DO
        IF Formal.check THEN
          Formal.Invariant((0 <= j) & (j <= i) & (i < n));
          Formal.Invariant(Formal.Implies((0 <= k) & (k < i) & (k # j - 1), a[k] <= a[k + 1]));
          Formal.Invariant(Formal.Implies((0 < j) & (j < i), a[j - 1] <= a[j + 1]));
          Formal.Invariant(Count(a, v, 0, n) = Count(a0, v, 0, n));
          Formal.Decreases(j);
          a1 := a
        END;
        t := a[j]; a[j] := a[j - 1];
        IF Formal.check THEN CountUpd(a1, a, j, v, 0, n); a1 := a END;   (* экземпляр леммы *)
        a[j - 1] := t;
        IF Formal.check THEN CountUpd(a1, a, j - 1, v, 0, n) END;
        DEC(j)
      END;
      INC(i)
    END;
    IF Formal.check THEN
      Formal.Ensures(Formal.Implies((0 <= k) & (k < n - 1), a[k] <= a[k + 1]));
      Formal.Ensures(Count(a, v, 0, n) = Count(a0, v, 0, n))
    END
  END Sort;
END FormalSortPerm.
```

## 3. Идиомы

| Нужно | Пишем | Верификатор видит |
|---|---|---|
| предусловие | `Formal.Requires(c)` на верхнем уровне тела | `requires: c` |
| постусловие | `Formal.Ensures(c)` на верхнем уровне тела (место не важно; на всех выходах) | `ensures: c` |
| импликация | `Formal.Implies(a, b)` | `a -> b` |
| результат функции | `Formal.ResultInt()` / `ResultBool()` в `Ensures` | `result` |
| старое значение | `Formal.OldInt(e)` в `Ensures` | `old(e)` |
| снимок | `x := e` в ведущем блоке (e без локальных) | в requires/ensures `x` → `old(e)`; в инвариантах `x` — переменная |
| ∀ | `Formal.AnyInt()` прямо в выражении — новая переменная; `k := Formal.AnyInt()` — именованная | `FORALL k: TRUE -> …` над **каждым предложением** с `k` |
| инвариант, мера цикла | `Formal.Invariant(c)`, `Formal.Decreases(v)` в блоке в начале тела `WHILE`/`REPEAT` | `invariant:` / `decreases:` головы цикла |
| призрачный код | присваивание в блоке; цель — локальная | код для верификатора; вне блоков её трогать нельзя |
| функция спецификаций | процедура, первый блок — `Formal.Pure` (и `Formal.Decreases` — мера); тело — `IF/ELSIF/ELSE` и `RETURN` | `function:`/`definition:` (`ITE`)/`measure:` |
| ∃, перестановка, сумма | рекурсивная функция с `Formal.Pure` (`Count`, `Contains`, `Sum`) | `define-fun-rec` |
| лемма | процедура с `Formal.Lemma`: `Requires` — гипотезы, `Ensures` — заключение, `Formal.Lean(…)` — тактики | `lemma:` + `lean:`; доказывается отдельно (Z3 или Lean) |
| применить лемму | вызов леммы в блоке: `CountUpd(a1, a, j, v, 0, n)` | гипотезы с фактическими параметрами — проверка; заключение — допущение в этой точке |

**Квантор.** Область `AnyInt` — одно предложение (`Requires`/`Ensures`/`Invariant`/гипотеза леммы).
`Formal.Requires(P(k))` с `k := AnyInt()` означает «для всех k: P(k)». Формула «(∀k. H(k)) → C» в
лемме получается так: гипотеза `Requires(H(k))` — своё предложение, заключение `Ensures(C)` — своё. Квантор
всеобщности над предложением — это сильнейшая (то есть безопасная) трактовка: требование «для любого
k» нельзя случайно ослабить до «для некоторого». ∃ напрямую не выражается; его пишут рекурсивной функцией
(«найдётся i < n с a[i] = x» — `Contains(a, x, 0, n)`) или через отрицание ∀.

**Перестановка** — «для любого v Count(a, v) не изменился». Вход сохраняется призрачным снимком `a0 := a`.
В `Ensures` снимок становится `old(a)`, в инвариантах цикла остаётся переменной. Сам `old` в инвариантах
верификатор не поддерживает. Массив снимка должен иметь тот же тип, что и параметр: копировать открытый
массив `ARRAY OF INTEGER` в CP нельзя, поэтому `Sort` работает с `Vec = ARRAY N OF INTEGER`.

**Леммы в точке вызова.** Как сохраняется Count при обмене двух элементов, Z3 сам не выводит: нужна
индукция. Лемма `CountUpd` говорит, как меняется Count при записи одного элемента. Её доказывает Lean (тактики
в `Formal.Lean`). Вызов леммы в блоке устроен как вызов процедуры: гипотезы с фактическими параметрами —
обязательство (`ASSERT (check)`), заключение — допущение в этой точке. Переменные `AnyInt` вызывающего (здесь
`v`) уходят под квантор, поэтому экземпляр верен для любого v. Лемма в общем виде остаётся отдельным
обязательством: если её не доказал ни Z3, ни Lean, всё, что от неё зависит, — UNKNOWN (`--no-lean`:
29 из 33 UNKNOWN). Без вызовов в точке Z3 модульную аксиому не применял: в ней два массива и квантор в
гипотезе, хорошего триггера для неё нет.

## 4. Что делает верификатор

`bb/Obv/Mod/Formal.cp` (`ObvFormal`) работает при разборе CP, до `ObvCpLower`:

- блок `IF F.check THEN … END` (без `ELSIF`/`ELSE`; `F` — любой псевдоним `Formal`) убирается. Контракты
  уходят в аннотации процедуры или головы цикла — в ту же структуру, что дают `(*@ … *)`. Призрачные
  присваивания и экземпляры лемм остаются на месте блока;
- процедуры `Pure`/`Lemma` удаляются из модуля. Их `function:`/`definition:`/`measure:`/`lemma:`/`lean:`
  прикрепляются к первой обычной процедуре. Импорт `Formal` снимается, заглушка модуля `Formal` не нужна;
- проверяется дисциплина призрачного кода: цели присваиваний в блоках — локальные, код вне блоков их не
  читает и не пишет (`examples/formal/GhostBad.cp` — ошибка). Поэтому вставка призрачного кода не меняет
  поведения программы, и доказанное для программы с призрачным кодом верно и без него;
- `ObvPure.Purify` сохраняет инварианты и меру `Formal` (а не только кандидатов из условия цикла);
  `ObvVc`: призрачный `ASSERT` с тегом `check` (экземпляр леммы) — допущение. В `--safety` он пропускается:
  лемм `--safety` не знает.

Дальше всё как обычно: `ObvSema`, VC, Z3, Lean (ADR 0013). Новой логики доказательства нет — только новый
вход для старых контрактов.

## 5. Во время выполнения (`check = TRUE`)

`Requires`/`Ensures`/`Invariant` — это `ASSERT` с кодами 20/60/100, `Decreases` — `ASSERT(v >= 0, 101)`.
Проверка честная, но частичная:

- `AnyInt` даёт 0 — проверяется один частный случай квантора. Если контракт верен, этот случай тоже верен,
  поэтому ложных трапов нет;
- выражение с `ResultInt`/`OldInt` не проверяется: функции ставят флаг, ближайший контракт его снимает и
  пропускает проверку;
- `Ensures` проверяется там, где стоит. Поэтому блок с `Ensures` ставят в конец тела, перед `RETURN`;
  верификатору место не важно;
- `Implies` — обычная функция и вычисляет оба аргумента. `Implies(k < n, a[k] = x)` может выйти за границу,
  если `AnyInt` даёт недопустимый индекс; в примерах 0 допустим;
- функции `Pure` и леммы исполняются как обычный код: лемма проверяет свои `Requires`/`Ensures` на
  фактических параметрах.

`scripts/formal_compile.sh` компилирует `FormalRun` с `check = TRUE` и запускает: сортировка, все контракты
`Constructs`, трапа нет.

## 6. Сравнение

| | `(*@ … *)` | `Formal` | .NET Code Contracts |
|---|---|---|---|
| язык | комментарии, свой синтаксис | обычный CP, вызовы | обычный C#, вызовы `Contract.*` |
| проверка типов контракта | только верификатором | компилятором BlackBox | компилятором C# |
| во время выполнения | нет (`bin/obv instrument` для O7) | `check = TRUE`, частично | перезапись IL (`ccrewrite`) |
| ∀/∃ | `FORALL`/`EXISTS` | `AnyInt` (∀), ∃ — через рекурсию | `Contract.ForAll`/`Exists` (конечные диапазоны, исполняются) |
| `old`, `result` | `old(e)`, `result` | `OldInt(e)`, `ResultInt()` | `Contract.OldValue(e)`, `Contract.Result<T>()` |
| постусловие на всех выходах | да | да для верификатора; во время выполнения — там, где стоит | да: `ccrewrite` переносит `Ensures` из начала тела на каждый выход |
| мёртвый код без проверок | — (комментарии) | `IF Formal.check` (константа) | `[Conditional("CONTRACTS_FULL")]` |
| функции спецификаций | `function:`/`definition:` | `Formal.Pure` + тело-выражение | `[Pure]` (атрибут, не проверяется) |
| леммы | `lemma:`/`lean:` | `Formal.Lemma`, вызов — экземпляр | нет |
| призрачный код | нет (кроме `ghost field`) | присваивания в блоках, проверка дисциплины | нет |
| многословность | меньше | больше: `Formal.Implies(…)`, `IF Formal.check THEN … END` | средняя |
| чужие модули | `stubgen` переносит `(*@ *)` | `stubgen` переносит (переводит в `(*@ *)`, с функциями `Pure`) | контракты в сборках-спутниках |

Code Contracts — ближайший родственник. Тот же приём: контракт как вызов библиотеки, который компилятор
проверяет как код, а инструменты читают как спецификацию. Их уроки — `Ensures` в начале метода требует
перезаписи кода, а без поддержки компилятора экосистема заглохла (не перенесены в .NET Core). Мы отличаемся
тем, что во время выполнения ничего не перезаписываем: верификатор понимает постусловие где угодно, а для
проверки во время выполнения блок ставят в конец. И `check` — константа, а не условная компиляция: блок
целиком исчезает из кода.

## 7. Ограничения

- **Многословие.** `Formal.Implies(a, b)` вместо `a -> b`, `IF Formal.check THEN … END` вокруг каждой
  группы. Короткий псевдоним (`IMPORT F := Formal`) помогает отчасти.
- **Нет ∃ и связанных переменных внутри выражения**: ∀ только над предложением целиком. Вложенные
  кванторы («для всех i существует j») пишутся вспомогательной функцией `Pure`.
- **Межмодульность** (раздел 9). `stubgen` переносит контракты `Formal` экспортных процедур, но не всё:
  не переносятся предложения о закрытом состоянии модуля, функции `Pure`, определение которых упоминает
  константы модуля и леммы. Такой вызов идёт без этого предложения контракта. Контракты методов
  попадают в заглушку только для чтения (раздел 11).
- **Снимок массива** — только для массивов с именованным типом (CP не присваивает открытые массивы).
  `old` в инвариантах цикла не поддержан, поэтому нужен снимок.
- **`--safety`** не поддерживает рекурсивные функции спецификаций: модуль с `Pure`-рекурсией там
  отвергается целиком. Модули без рекурсии (`Requires`/`Ensures`/инварианты/∀) в `--safety` работают.
- **Контракты абстрактных методов и процедурных типов** — процедуры-контракты `X_Contract` с меткой
  `Formal.Contract` (раздел 11). Ограничения там же.
- **Контрпримеры.** У сломанных двойников (`SortPermBad.cp`) вердикт UNKNOWN, а не FAIL: в модуле есть
  рекурсивная `Count`, и Z3 не строит модель. Это не PASS, но и не контрпример.
- **Ресурсы времени выполнения.** `Count` в контрактах при `check = TRUE` даёт O(n²) на каждую итерацию.
  Для проверок это допустимо, для рабочих сборок — нет (там `check = FALSE`).
- Тактики Lean в строке CP: только ASCII (`<-`, `/\`, `forall`), без `"`. Длинные строки делятся на
  несколько вызовов `Formal.Lean`.

## 8. Результаты пилота

| Файл | Что | Итог |
|---|---|---|
| `examples/formal/SortPerm.cp` | вставки: упорядоченность + перестановка | 33/33 PROVED (лемма `CountUpd` — Lean), ~7 с |
| `examples/formal/SortPermBad.cp` | дубль элемента; перевёрнутое сравнение | 59 PROVED, 3 UNKNOWN (не PASS) |
| `examples/formal/Constructs.cp` | по примеру на конструкцию (лемма `TriStep` — Z3) | 27/27 PROVED |
| `examples/formal/GhostBad.cp` | призрачная переменная в коде | ошибка `ObvFormal` |
| `examples/formal/srcroot/` | контракты через заглушку `stubgen` (раздел 9) | FormalLib 31/31, FormalUse 9/9 PROVED; FormalUseBad 2 FAIL |
| `examples/formal/srcroot/FormalSortCmp*.cp` | процедурный тип с контрактом: сортировка с процедурой сравнения (раздел 11) | FormalSortCmp 33/33 PROVED; FormalSortCmpUse: Gt PROVED, Lt и Raw — 2 FAIL |
| `examples/formal/Shapes.cp` | контракт `ABSTRACT`- и `EXTENSIBLE`-метода, два переопределения (раздел 11) | Square PROVED, Rect — 1 FAIL; вызовы по спецификации PROVED |
| `scripts/formal_compile.sh` | компилятор BlackBox; мёртвый код; `check = TRUE` | все модули компилируются; 408 = 408 байт; запуск без трапа |

Эталоны: `tests/golden/manifest.tsv` (sema, verdict `Constructs`), `tests/golden/formal/*.json`;
`scripts/gate.sh`, раздел `formal`.

**Вывод.** Внутренний DSL выражает всё, что нужно для сложной функциональной спецификации: кванторы,
перестановку, рекурсивные функции, леммы с доказательством на Lean. Язык и компилятор не меняются, и
типы контрактов проверяет компилятор. Плата — многословие. Межмодульность закрыта `stubgen` (раздел 9),
кроме методов и лемм. Контракты абстрактных методов и процедурных типов дают процедуры-контракты (раздел 11),
так что `(*@ *)` нужен только в заглушках и слоях аннотаций.

## 9. Межмодульность: `stubgen` и `--src-root`

Модуль, который импортирует `Formal`, `bin/obv stubgen` (и `verify --src-root`, который собирает заглушки
на лету) разбирает целиком (`ObvO7Parse`, CP). `ObvFormal` переводит блоки в `requires`/`ensures` и
запоминает их для `ObvStubGen`. Предложение экспортной процедуры попадает в заглушку как `(*@ … *)` с
пометкой строки исходника. Политика та же, что для ASSERT (ADR 0012 п. 58). Предложение может упоминать
параметры (в `Requires` — не `OUT`; в `Ensures` параметр-значение не должен меняться в теле, блоки `Formal`
не в счёт), константы, типы, стандартные функции, константы и типы импортированных модулей, переменные
кванторов (`AnyInt`), `result`, `old` и переносимые функции `Pure`. Остальное (закрытые переменные модуля)
не переносится, вместо него в заглушке комментарий `not carried`. Импорт `Formal` из заглушки убран.

Функция `Pure` переносима, если её определение и мера говорят только о её параметрах, стандартных
функциях и других переносимых `Pure`. Констант там быть не должно: тело функции вычисляется в модуле
клиента, где у констант другие имена. Нужные функции выписываются перед первым контрактом, который их
использует, как `function:`/`definition:`/`measure:` с именем `Модуль_Имя`, транзитивно. Заглушка
(`ObvStubs`) теперь объявляет функции спецификаций: их собирает тот же код, что и для модуля
(`ObvSema.CollectSpecFunctions` через `ObvStubs.specHook`). Клиент добавляет их в свою таблицу. Если имя
совпадает с именем клиента — ошибка, а не тихая подмена. Меру рекурсивной функции из заглушки клиент не
доказывает заново: её доказывает сам модуль, как и прочие контракты заглушки («верны, только если этот
модуль проверен»).

`examples/formal/srcroot/FormalLib.cp`, сокращённо, и что из него получается:

```pascal
PROCEDURE InRange (i, n: INTEGER): BOOLEAN;
BEGIN IF F.check THEN F.Pure END; RETURN (0 <= i) & (i < n) END InRange;

PROCEDURE Get* (IN a: ARRAY OF INTEGER; i: INTEGER): INTEGER;
BEGIN
  IF F.check THEN F.Requires(InRange(i, LEN(a))); F.Ensures(F.ResultInt() = a[i]) END;
  RETURN a[i]
END Get;
```

```
PROCEDURE Get ( IN a : ARRAY OF INTEGER ; i : INTEGER ) : INTEGER;
  (* FormalLib.cp:16: Formal.Pure InRange *)
  (*@ function: FormalLib_InRange(i: INTEGER; n: INTEGER): BOOLEAN *)
  (*@ definition: FormalLib_InRange(i, n) = ((0 <= i) & (i < n)) *)
  (* FormalLib.cp:47: Formal.Requires *)
  (*@ requires: FormalLib_InRange(i, LEN(a)) *)
  (* FormalLib.cp:47: Formal.Ensures *)
  (*@ ensures: (result = a[i]) *)
```

Там же `Fill` (`AnyInt` → `FORALL k`), `Swap` (снимок `a0 := a` → `old(a[i])`), `Total` (рекурсивная `Sum`
с мерой), `Bump` (контракт о закрытом счётчике — не переносится). `FormalUse` доказан по заглушке
(9/9), `FormalUseBad` — два FAIL в точках вызова (`Div` с возможным 0, `Get` за границей). Все три
компилируются BlackBox (`scripts/formal_compile.sh`). Эталоны: `tests/golden/formal/srcroot/`.

Попутно исправлено: элемент снимка массива в контракте (`a0[j]` при `a0 := a`) печатался как `old(a)[j]`,
а такой формы нет в языке спецификаций. Теперь он печатается как `old(a[j])`. Это допустимо только тогда,
когда индекс одинаков до и после вызова: переменные `AnyInt`, литералы или параметры-значения, которые
тело не меняет. Иначе выдаётся ошибка `ObvFormal`.

## 10. Родственные работы в мире Oberon (справка, без задач)

**Комментарии `(** *)`: «экспортированные комментарии».**

- Это соглашение самого BlackBox, а не правило языка: в отчёте о Component Pascal его нет. Оно записано в
  `Docu/BB-Rules` (Programming Conventions), раздел о комментариях: комментарии, которые относятся к
  интерфейсу, а не к реализации, получают дополнительную звёздочку, «знак экспорта для комментария»,
  например `(** guard for xyz command **)`. Сверено с active_bb `Docu/BB-Rules.md`, строка 68.
- В ETH Oberon инструмент Watson (раньше Def) строил DEFINITION модуля из исходника. Он переносил туда:
  - комментарии `(** *)`;
  - пред- и постусловия из `ASSERT` по кодам: 100–109 — предусловие, 120–129 — постусловие.

  По сути это stubgen 1990-х. Коды у Watson свои, не BlackBox-овские 20–59 и 60–99.
  Источник: ethoberon.ethz.ch/ethoberon/tutorial/Watson.html.
- Для контрактов `(** *)` не нужны: для компилятора это просто текст, как `(*@ *)`, а контракты `Formal`
  проверяет компилятор. Полезная мысль на будущее: stubgen мог бы переносить `(** *)` в `.def` как
  документацию, так же как Watson.

**МультиОберон (Д. В. Дагаев, github.com/dvdagaev/Mob).**

- В `(** … **)` пишутся метаданные модуля в форме «ключ = значение»: `project`, `contributors`, `license`,
  `narrative`. Это описание проекта и тестов, а не контракты. В руководствах (UserMan/ProgDescr 1.3) и README
  про инварианты и пред-/постусловия ничего нет (проверено 2026-12-24).
- Главная идея МультиОберона — ограничительная семантика: оператор `RESTRICT` объявляет запрещённые модулю
  возможности языка, компилятор это гарантирует. Например, `RESTRICT -SYSTEM, -WHILE*, -PROCEDURE(PROCEDURE)`
  запрещает SYSTEM, циклы по условию и рекурсию. Сделано для систем АЭС категории А. Источник: Дагаев Д. В.,
  «Ограничительная семантика языка в системе МультиОберон», Программные системы и вычислительные методы,
  2023, № 1.
- Связь с верификацией: модуль с `RESTRICT -SYSTEM` проверять проще и честнее. В пилоте ядра именно SYSTEM
  дал допущение о непересечении объектов одного «сырого» типа (см. `findings/kernel_allocator_pilot.md`).
  Верификатор мог бы учитывать объявленные ограничения. Это тема для разговора с автором, не задача.

## 11. Контракты процедурных типов и абстрактных методов

Материал: `findings/eth_verification_survey.md`, п. 3 рекомендаций (замыкания Prusti, Kassios–Müller).

**Синтаксис.** У процедурного типа и у метода без тела нет места для блока `IF Formal.check`. Контракт пишется
в отдельной *процедуре-контракте*: её имя `X_Contract`, первый оператор — блок с меткой `Formal.Contract`,
дальше в блоке — обычные `Requires`/`Ensures` (и `x := Formal.AnyInt()`). Тело после блока не важно (`RETURN 0`),
процедура никогда не вызывается. Компилятор BlackBox проверяет типы контракта как обычно.

- `X` — процедурный тип модуля: контракт этого типа. Параметры процедуры-контракта должны совпадать с
  параметрами типа (имена, способ передачи, типы), иначе ошибка `ObvFormal`. Процедура из модуля удаляется,
  предложения становятся аннотациями типа — тем же, что `(*@ requires/ensures *)` перед типом в O7 или в
  заглушке (механизм `T.Proc.contract` уже был).
- `X = T_M` — метод `M` с приёмником типа `T`, объявленный `ABSTRACT`, `EMPTY` или `EXTENSIBLE`
  (открытая привязка): спецификация динамически связанного метода. Первый параметр — приёмник. Если
  приёмник — указатель, к спецификации добавляется `requires: r # NIL` (как `ASSERT(r # NIL, 20)` в начале
  тела метода). Процедура остаётся в модуле как контракт без тела (`dynSpec`, сама не проверяется).
- У `EXTENSIBLE`/`EMPTY`-метода с телом без явной `T_M_Contract` спецификацией служит его собственный
  контракт (блок в теле): верификатор копирует его `requires`/`ensures`.

```pascal
TYPE Greater* = PROCEDURE (x, y: INTEGER): BOOLEAN;
PROCEDURE Greater_Contract (x, y: INTEGER): BOOLEAN;
BEGIN IF F.check THEN F.Contract; F.Ensures(F.ResultBool() = (x > y)) END; RETURN FALSE END Greater_Contract;

PROCEDURE (s: Shape) Area* (): INTEGER, NEW, ABSTRACT;
PROCEDURE Shape_Area_Contract (s: Shape): INTEGER;
BEGIN IF F.check THEN F.Contract; F.Ensures(F.ResultInt() >= 0) END; RETURN 0 END Shape_Area_Contract;
```

Почему так, а не соглашение `TPre`/`TPost`: одна процедура на контракт, привычные `Requires`/`Ensures`,
`result`/`old`/`AnyInt` работают без изменений; имя `X_Contract` совпадает с внутренним именем метода
`T_M` у верификатора и в заглушках. Метка `Formal.Contract` обязательна: процедура с именем `X_Contract` без
неё — обычная процедура.

**Вызов.** Вызов через процедурную переменную: `procedure variable is not NIL`, предусловие типа —
обязательство, рамка — всё, что может изменить чужая процедура (свои и импортные глобальные, куча, `VAR`-
аргументы), постусловие типа — допущение (`ObvVc.ExecIndirectCall`, было). Вызов `x.M()` с открытой
привязкой: `ObvCpLower` ищет от статического типа `x` вверх ближайшую спецификацию `T_M_Contract` и
переписывает вызов в `T_M_Contract(x, …)`. Дальше это вызов контракта без тела с рамкой непривязанного метода
(`ObvSema.NoteMethod`, `ObvVc.HavocImportedState`), с проверкой инварианта модуля до и допущением после.
Без спецификации вызов, как раньше, не поддержан в режиме контрактов (в `--safety` — хавок).

**Поведенческая подтипизация.** Передача процедуры как значения типа (присваивание, аргумент) доказывает
`type.pre ⇒ impl.pre` и `old(type.pre) ∧ impl.post ⇒ type.post` (`ObvVc.CheckProcFlow`/`EmitRefinement`, было;
теперь контракт типа приходит и из заглушки — `ObvStubs` строит его из аннотаций типа). Каждое
переопределение `U_M` метода со спецификацией `S` (ближайшей выше `U`, или явной `U_M_Contract`) доказывает то
же для `S` и собственного контракта `U_M` (`ObvVc.EmitOverride`) в начале проверки `U_M`: приёмник уже типа `U`,
рамка — вычисленная рамка `U_M`. Метки: `precondition #k of U_M follows from the contract of S`,
`postcondition #k of S follows from the contract of U_M` (вид `proc_refinement`).

**`stubgen`.** Контракт процедурного типа переносится в заглушку как `(*@ requires/ensures *)` перед типом
(политика FOk, как для процедур). Клиент проверяет по нему вызовы и передачи (`FormalSortCmpUse`: `Lt`, `Raw` —
FAIL). Контракт метода (`T_M_Contract`, иначе собственный) переносится на псевдопроцедуру `T_M` заглушки —
только для чтения: привязку методов импортных типов `ObvCpLower` не строит, такие вызовы по-прежнему
хавочатся, а переопределения импортных методов в клиенте подтипизацию не доказывают (`TCB.md`).

**Ограничения.** Спецификация говорит о параметрах и куче через них (в подтипизации нет глобальных переменных
модуля: у процедурного типа их и не может быть). `Modifies` нет — рамка вызова по спецификации полная.
Переопределения в других модулях доверены. В JSON `verify` процедура, пропущенная как неподдержанная
(например, функция спецификаций в мере цикла), не видна — замечено попутно, не исправлено.

