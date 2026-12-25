MODULE FormalBag;
(* Владение в духе Rust (formal-module.md, раздел 15; type-system-extensions.md, раздел 4): политика модуля —
	первым блоком IF Formal.check в BEGIN. Item линейный: у каждого объекта одна владеющая ссылка;
	Bag владеет тем, что лежит в items. «Забирает / одалживает» верификатор выводит по телу. *)

	IMPORT F := Formal;

	CONST cap* = 16;

	TYPE
		Item* = POINTER TO RECORD val*: INTEGER END;
		Bag* = POINTER TO RECORD items: ARRAY cap OF Item; n: INTEGER END;

	VAR total: INTEGER;

	(* выведено: забирает x (запись в поле владельца) *)
	PROCEDURE (b: Bag) Put* (x: Item), NEW;
	BEGIN
		IF F.check THEN F.Requires((b.n >= 0) & (b.n < cap)); F.Ensures(b.n = F.OldInt(b.n) + 1) END;
		b.items[b.n] := x; INC(b.n)
	END Put;

	(* извлечение из контейнера: x := b.items[k] — заём слота; запись в тот же слот (очистка) делает его владеющим
		(призрачное происхождение слота), RETURN — перемещение к вызывающему. F.Fresh — для проверки во время
		выполнения: объект, отданный в Put/Add через F.Give, снова у владельца *)
	PROCEDURE (b: Bag) Take* (): Item, NEW;
		VAR x: Item;
	BEGIN
		IF F.check THEN F.Requires((b.n > 0) & (b.n <= cap)); F.Ensures(b.n = F.OldInt(b.n) - 1) END;
		DEC(b.n); x := b.items[b.n]; b.items[b.n] := NIL;
		IF F.check THEN F.Fresh(x) END;
		RETURN x
	END Take;

	(* выведено: заём — читает, ссылку не сохраняет *)
	PROCEDURE Show* (x: Item);
	BEGIN
		IF x # NIL THEN total := total + x.val END
	END Show;

	(* новый уникальный объект; RETURN — перемещение к вызывающему *)
	PROCEDURE New* (v: INTEGER): Item;
		VAR x: Item;
	BEGIN
		NEW(x); x.val := v; RETURN x
	END New;

	(* явная передача в контракте: нужна там, где тела нет; здесь — для проверки во время выполнения *)
	PROCEDURE (b: Bag) Add* (x: Item), NEW;
	BEGIN
		IF F.check THEN F.Requires((b.n >= 0) & (b.n < cap)); F.Give(x); F.Ensures(b.n = F.OldInt(b.n) + 1) END;
		b.Put(x)
	END Add;

	(* клиент: заём, затем передача; после передачи x не трогается, переприсваивание оживляет *)
	PROCEDURE Fill* (b: Bag);
		VAR x, y: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n + 2 < cap)) END;
		NEW(x); x.val := 1; Show(x); x.val := 2;
		b.Put(x);
		x := New(3); y := x; Show(y);
		b.Add(y);
		NEW(x); b.Put(x)
	END Fill;

	(* взять и вернуть: Take отдаёт владеющую ссылку, Show одалживает, Put забирает *)
	PROCEDURE Cycle* (b: Bag);
		VAR x: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n > 0) & (b.n <= cap)) END;
		x := b.Take(); Show(x); b.Put(x)
	END Cycle;

	(* значение из поля владельца — заём: читать можно *)
	PROCEDURE Sum* (b: Bag): INTEGER;
		VAR i, s: INTEGER; x: Item;
	BEGIN
		IF F.check THEN F.Requires((b # NIL) & (b.n >= 0) & (b.n <= cap)) END;
		s := 0; i := 0;
		WHILE i < b.n DO
			IF F.check THEN F.Invariant((0 <= i) & (i <= b.n) & (b.n <= cap)) END;
			x := b.items[i]; IF x # NIL THEN s := s + x.val END; INC(i)
		END;
		RETURN s
	END Sum;

BEGIN
	IF F.check THEN
		F.Linear("Item");
		F.Owner("Bag", "items")
	END;
	total := 0
END FormalBag.
