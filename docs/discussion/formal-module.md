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
| чужие модули | `stubgen` переносит `(*@ *)` | `stubgen` пока **не** переносит | контракты в сборках-спутниках |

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
- **Межмодульность.** `stubgen` переносит `(*@ *)` и ASSERT в заглушки, а блоки `Formal` — пока нет. Чужой
  модуль с контрактами `Formal` вызывается без контракта.
- **Снимок массива** — только для массивов с именованным типом (CP не присваивает открытые массивы).
  `old` в инвариантах цикла не поддержан, поэтому нужен снимок.
- **`--safety`** не поддерживает рекурсивные функции спецификаций: модуль с `Pure`-рекурсией там
  отвергается целиком. Модули без рекурсии (`Requires`/`Ensures`/инварианты/∀) в `--safety` работают.
- **Контракты абстрактных методов и процедурных типов** не выражаются: у них нет тела, куда поставить блок.
  Здесь нужен `(*@ *)` или заглушка.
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
| `scripts/formal_compile.sh` | компилятор BlackBox; мёртвый код; `check = TRUE` | все модули компилируются; 408 = 408 байт; запуск без трапа |

Эталоны: `tests/golden/manifest.tsv` (sema, verdict `Constructs`), `tests/golden/formal/*.json`;
`scripts/gate.sh`, раздел `formal`.

**Вывод.** Внутренний DSL выражает всё, что нужно для сложной функциональной спецификации: кванторы,
перестановку, рекурсивные функции, леммы с доказательством на Lean. Язык и компилятор не меняются, и
типы контрактов проверяет компилятор. Плата — многословие и межмодульность (`stubgen`). Чего `Formal` не
даёт вовсе — контрактов абстрактных методов. Это аргумент держать оба входа: `Formal` в телах процедур,
`(*@ *)` для интерфейсов и заглушек.
