# Верификация программ в ETH Zurich: обзор и что перенести

Вопрос: какие идеи ETH (кафедры Meyer и Müller) закрывают наши пробелы: алиасинг (D1), инварианты записей
(`<T>Inv`), рамки (`Modifies`), контракты абстрактных методов и процедурных типов, леммы, контрпримеры при
рекурсивных функциях спецификаций, промежуточный язык, триггеры, завершаемость.  Код верификатора не менялся.

Оговорка об источниках: ниже пересказано только то, что видно в цитируемых текстах (аннотации, введения,
определения).  Где деталь не проверена по источнику, это сказано явно.

## 1. Кафедра Bertrand Meyer (Chair of Software Engineering)

### AutoProof (Eiffel → Boogie → Z3)

- Что: «auto-active» верификатор Eiffel: пользователь пишет код с аннотациями, доказательство автоматическое.
  Проверяет пред/постусловия и рамки, сохранение инвариантов классов, предусловия вызовов, завершение циклов
  и рекурсивных вызовов, отсутствие переполнений и разыменований `Void`.
- Аннотации вне языка: «пустые» фиктивные фичи в утверждениях (`modify (set)`, `read`-клаузы в предусловии)
  и `note`-клаузы (`note status: ghost`, леммы как процедуры, модельные запросы — `model`), которые компилятор
  Eiffel игнорирует.  Это ровно наш подход `Formal`: спецификация — обычный код, компилятор её не видит.
- Инварианты — semantic collaboration (SC): методология семейства Boogie (объекты open/closed, инвариант
  обязан держаться только у closed), плюс владение (`owns`, `owner`) и для неиерархических зависимостей —
  призрачные множества `subjects`/`observers`.  Допустимость инварианта (Def. 1 в FM'14): (A1) читает только
  `Current`, `owns`, `subjects`; (A2) каждый subject знает `Current` в своих `observers`; (A3) инвариант
  сохраняется при любом присваивании `s.a := y`, удовлетворяющем guard (update guard); (A4) синтаксически не
  упоминает `closed`/`owner`.  Обязательства: допустимость каждого инварианта + предусловие каждого
  присваивания в кучу.  Глобальная корректность: `∀o: o.closed ⇒ o.inv`.  Полезные умолчания снижают
  разметку.
- Наследование/динамическое связывание и полный синтаксис wrapped/unwrapped — в статье, по выдержкам не
  проверено подробно.
- Источники: Polikarpova, Tschannen, Furia, Meyer, «Flexible Invariants Through Semantic Collaboration», FM 2014
  — https://arxiv.org/abs/1311.6329 , https://se.inf.ethz.ch/people/polikarpova/publications/fm14.pdf ;
  страница SC с задачами (observer, iterator, master clock, DLL, composite, PIP) —
  https://se.inf.ethz.ch/people/polikarpova/sc ; Tschannen, Furia, Nordio, Polikarpova, «AutoProof: Auto-Active
  Functional Verification of Object-Oriented Programs», TACAS 2015 —
  https://link.springer.com/content/pdf/10.1007/978-3-662-46681-0_53.pdf ; курс ETH с Boogie/AutoProof —
  https://se.inf.ethz.ch/courses/2014b_fall/sv/exercises/problems4.pdf .
- AutoTest/EVE: EVE — исследовательская ветка EiffelStudio, где живёт AutoProof (страница SC).  AutoTest
  (контракты как оракул случайного тестирования) отдельно не исследовался.
- Eiffel-контракты vs коды ASSERT BlackBox: в Eiffel `require`/`ensure`/`invariant` — синтаксис языка; в BB —
  соглашение по кодам (`ASSERT` 20–59 пред, 60–99 пост, 100–120 инвариант, см. README).  Мы уже читаем коды
  как контракты; у Eiffel нет аналога «ASSERT посреди тела как инварианта цикла».

## 2. Кафедра Peter Müller (Programming Methodology) и Boogie/Spec#

### Boogie-методология и Boogie IVL (MSR, Leino и др.; Müller — соавтор последующих работ)

- Методология инвариантов: у каждого объекта спецполя `inv` (до какого класса инвариант держится) и
  `exposed`; менять их можно только `pack o as T` (проверяет инвариант `T`) и `unpack o from T`.  Системные
  инварианты гарантируют, что у не-exposed объекта инвариант держится, а компоненты владельца не exposed.
  Методология заодно решает, что метод вправе менять (рамка через владение).
  Barnett, DeLine, Fähndrich, Leino, Schulte, «Verification of object-oriented programs with invariants», JOT 3(6)
  2004 — http://jot.fm/issues/issue_2004_06/article2 (расширенный тезис — http://cs.ru.nl/ftfjp/2003/20.pdf ).
- Boogie IVL: промежуточный язык с математической и императивной частями (полиморфизм, кванторы,
  недетерминизм, `assume`/`assert`, `havoc`), общий фронтенд для Spec#, VCC, Dafny, AutoProof.
  Leino, «This is Boogie 2», 2008 — https://www.microsoft.com/en-us/research/publication/this-is-boogie-2/ ;
  лекция ETH — https://ethz.ch/content/dam/ethz/special-interest/infk/chair-program-method/pm/documents/Education/Courses/SS2017/Program%20Verification/08-Boogie.pdf .

### Viper (Silver; Silicon, Carbon)

- Промежуточный язык с родными правами доступа (permissions) в стиле implicit dynamic frames: `acc(e.f)` —
  право на поле; доступ к ячейке только при праве; права передаются через пред/постусловия и инварианты циклов;
  дробные права (`acc(x.f, 1/2)` — читать, не писать); `&&` мультипликативен для прав
  (`acc(x.f,1/2) && acc(x.f,1/2)` = полное право), отсюда непересечение без явных `#`.  Предикаты, чистые
  функции, quantified permissions, magic wands, `perm(o.f)`, `forperm`.
- Два бэкенда: Silicon (символьное исполнение, Z3 напрямую) и Carbon (VCG через Boogie).
- Источники: Müller, Schwerhoff, Summers, VMCAI 2016 — https://pmpub.inf.ethz.ch/publications/MuellerSchwerhoffSummers16.pdf ;
  сайт — https://viper.ethz.ch/viperonline ; диссертация Schwerhoff (Silicon) —
  https://research-collection.ethz.ch/bitstreams/d54849c9-f1d9-4c9e-bc56-574c686dd5b9/download ;
  слайды Summers 2015 — https://fastpl.doc.ic.ac.uk/icw2015/Slides/Alex-Summers.pdf .

### Prusti (Rust → Viper)

- Ключевая идея: из проверки типов/заимствований компилятора автоматически строится «core proof» в логике
  разделения (права Viper); пользователь пишет только функциональные свойства на выражениях Rust.  Рамка
  достаётся даром: `&mut` — эксклюзивная способность, `&` — разделяемая только для чтения, значит
  непересечение и отсутствие побочных эффектов через алиасы гарантированы типами.
  Astrauskas, Müller, Poli, Summers, OOPSLA 2019 — https://pm.inf.ethz.ch/publications/AstrauskasMuellerPoliSummers19b.pdf ;
  https://prusti.ethz.ch .
- Замыкания: specification entailment `cl |= |a| { requires P, ensures Q }` — требование к *любому* переданному
  замыканию; call description `cl(a) ~> {Q}` — «вызов был, и в его постсостоянии Q»; высший порядок кодируется
  в FOL через неинтерпретированные `pre(c, a)` / `post(c, c', a, r)`, вызов = assert pre, havoc захваченного
  состояния, assume post.  Wolff, Bílý, Matheja, Müller, Summers, OOPSLA 2021 —
  https://pm.inf.ethz.ch/publications/WolffBilyMathejaMuellerSummers21.pdf ; магистерская Wolff (там же ссылка на
  specification functions Kassios–Müller) —
  https://ethz.ch/content/dam/ethz/special-interest/infk/chair-program-method/pm/documents/Education/Theses/Fabian_Wolff_MS_Report.pdf .
- Nagini (Python) и Gobra (Go) — тоже фронтенды Viper; отдельно не исследовались.

### Axiom Profiler (триггеры)

- Анализ логов Z3: граф инстанцирований кванторов, автоматическое обнаружение и объяснение matching loops;
  нашёл ранее неизвестные циклы в пяти верификаторах.  Becker, Müller, Summers, TACAS 2019 —
  https://pm.inf.ethz.ch/publications/BeckerMuellerSummers19.pdf .

### Не исследовано по источникам

Контрпримеры Viper/Prusti (counterexample-генерация), завершаемость в Viper/Prusti (`decreases`), CAV 2024/2025
работы Eilers et al. (ссылки — на странице viper.ethz.ch) — упомянуты, содержимое не проверялось.

## 3. Oberon / Active Oberon / Zonnon

Поиск по research-collection.ethz.ch и спискам рассылки Oberon нашёл только работы по языку, компиляторам и
ядру (Active Oberon, Paco, Jaos, Aos/A2, модель памяти lock-free Active Oberon — https://lec.inf.ethz.ch/syscon/2019/download/syscon07.pdf ).
Работ ETH по формальной верификации Oberon-программ не найдено; в рассылке прямо: «I have not heard whether
formal verification was ever applied to the actual Oberon System 2013» —
https://lists.inf.ethz.ch/hyperkitty/list/oberon@lists.inf.ethz.ch/message/7WJXRLGCXYK4UUQXQGQQ7NHBPKJ7FP5P .
Вывод: не подтверждено (отсутствие находки, а не доказательство отсутствия).

## 4. Идея → пробел → перенос

| Идея (источник) | Наш пробел | Как перенести | Трудозатраты | Риск для soundness |
|---|---|---|---|---|
| Рамка из типов (Prusti): эксклюзивность `&mut` даёт непересечение | D1: VAR-аргумент vs глобал, который пишет вызываемая; сейчас ложное PROVED | `Vc.cp`: на контрактном вызове генерировать обязательство «адрес VAR-аргумента ≠ каждой записываемой вызываемой глобальной ячейке» (Naumann rule) — либо требовать, либо при равенстве моделировать запись в одну ячейку.  Синтаксиса не надо — рамка уже вычисляется | S–M | Закрывает известную дыру; ошибка в реализации даст ложный FAIL, не PROVED, если обязательство — assert |
| Права `acc` и мультипликативное `&&` (Viper) | Допущение непересечения сырых типов в пилоте ядра; `VAR p^.f` vs куча | Не тащить логику разделения целиком.  Сделать допущение явным: `(*@ disjoint: p, q *)` / `Formal.Disjoint(p, q)` в Requires, проверяемое у вызывающего; модель кучи — массивы полей (как сейчас), `VAR p^.f` — ссылка `(p, f)`, запись через неё обновляет массив поля | M | Уменьшает TCB (допущение становится обязательством) |
| pack/unpack, closed (Boogie, SC) | `<T>Inv` предполагается/проверяется на границах процедур без явной модели «когда держится» | `Sema.cp`/`Vc.cp`: призрачное поле `closed` на запись с `<T>Inv`; экспортированные процедуры: pre/post `closed ⇒ Inv`; `Formal.Unpack(x)`/`Formal.Pack(x)` для явных окон; умолчание — unpack на входе, pack на выходе для мутируемого VAR/указателя | M–L | Методология известная и доказанная; риск — в умолчаниях для чужих указателей (без владения — не предполагать инвариант чужих объектов) |
| Допустимость инварианта (SC, A1/A4) | Инвариант может читать что угодно — тогда чужие записи его ломают незаметно | Синтаксическая проверка в `Formal.cp`: `<T>Inv` читает только поля `x` и объектов, которые явно `Formal.Owns(x, y)`; иначе предупреждение/отказ | S | Только усиливает |
| `observers`/update guards (SC) | Неиерархические зависимости (кольцо Texts, DLL) | Отложить: дорого в разметке; пока FAIL/UNKNOWN честны | L | — |
| `modify`/`read`-клаузы (AutoProof), рамка через владение (Boogie) | `Modifies` не вошёл в Formal; межмодульные заглушки без рамки | `Formal.Modifies(g, p^.f)` в `IF Formal.check`, проверяется против вычисленной рамки тела (только если заявлено), в stubgen переносится в заглушку вместо «хавочить всё» | S–M | Проверка против вычисленной рамки — без новых доверенных утверждений; в заглушках без тела это допущение (как контракты сейчас) |
| Specification entailment / call description (Prusti closures), specification functions (Kassios–Müller) | Контракты абстрактных методов и процедурных типов не выражаются | Контракт на *типе*: процедура-спецификация `TPre(args)`/`TPost(args, res)` рядом с `TYPE T = PROCEDURE(...)` (аналог `<T>Inv`): вызов через переменную типа `T` = assert `TPre`, havoc рамки, assume `TPost`; присваивание `v := P` — обязательство «контракт P влечёт контракт T» (behavioral subtyping).  Абстрактные методы — то же, с проверкой переопределений | M | Нужна проверка подтипизации при каждом присваивании/переопределении, иначе ложное PROVED |
| Леммы как процедуры (`note` lemma, AutoProof; ghost) | Леммы у точки вызова | Уже близко: `Formal.Lemma`-процедура с Requires/Ensures, вызов в `IF Formal.check` = assume Ensures после assert Requires; доказательство — Z3 или Lean | S | Нет, если тело леммы проверено |
| Boogie/Viper как IVL | Мы эмитим SMT прямо | Не переходить: Boogie на .NET, Viper на Scala/JVM — тяжёлая зависимость, а Lean-ядро у нас своё.  Взять дисциплину: внутренний мини-IVL (assert/assume/havoc/call) между `Vc.cp` и печатью SMT — упростит рамки и тесты | M–L | Нейтрально; рефакторинг ловится голденами |
| Axiom Profiler | Кванторы и триггеры (`:pattern`), UNKNOWN по таймаутам | Включить в `--debug` вывод `:qid` на всех кванторах (частично есть: `objinv`) и лог `trace=true`; анализ — внешним Axiom Profiler | S | Нет |
| Завершаемость рекурсии (AutoProof проверяет и рекурсию) | Мутуальная рекурсия методов | `Formal.Decreases(e)` на процедуре; вызовы в той же компоненте сильной связности графа вызовов — обязательство «мера убывает, ≥ 0» | M | Нет (новые обязательства) |
| Контрпримеры | Рекурсивные функции спецификаций → UNKNOWN | Источника ETH не проверено; практический путь — ограниченное развёртывание `sf_F` до глубины k в отдельном sat-запросе и проверка модели исполнением (как `_bounded_reach_counterexample`) | M | Нет, если модель перепроверяется вычислением |

## 5. Рекомендация (топ-5)

1. **Закрыть D1 обязательством непересечения VAR-аргумента с записываемыми глобалами** (идея Prusti/Naumann) —
   S–M, устраняет единственное известное ложное PROVED.
2. **`Formal.Modifies`, проверяемый против вычисленной рамки и переносимый в stubgen** (AutoProof `modify`) — S–M,
   даёт межмодульным заглушкам рамку вместо «всё хавочится».
3. **Контракты процедурных типов и абстрактных методов через процедуры-спецификации `TPre`/`TPost` + проверка
   подтипизации** (Prusti closures, Kassios–Müller) — M, закрывает дыру, которую Formal сейчас не выражает.
   *Сделано* (24.12.2026): процедура-контракт `X_Contract` с `Formal.Contract`, `formal-module.md`, раздел 11.
4. **Явное `Formal.Disjoint` вместо неявного допущения в пилоте ядра** (права Viper в минимальном виде) — M,
   переводит допущение из TCB в обязательство.
5. **Модель `closed` + pack/unpack-умолчания для `<T>Inv` с синтаксической проверкой допустимости (SC A1/A4)** —
   M–L, делает инварианты записей модульными.
   *Сделано* (24.12.2026) для записей-переменных: умолчания, окна `Formal.Unpack`/`Pack`, допустимость
   (`formal-module.md`, раздел 13); модель «закрыт» для объектов в куче — осталось (TASK.md 13.5).

Не рекомендуется сейчас: переход на Boogie/Viper как бэкенд (зависимость, потеря контроля над TCB), полная
semantic collaboration с `observers` (дорого в разметке).
