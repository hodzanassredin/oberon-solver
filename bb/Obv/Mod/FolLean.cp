MODULE ObvFolLean;
(** Пакет bin/obv prove (ObvFol) -> теорема Lean 4 (TASK.md 10.1, открытая задача 10).

	Цель пакета, его предположения, леммы и аксиомы разворачиваются по определениям пакета
	(F.Unfold: остаются только встроенные операции) и печатаются одной теоремой
		theorem name : ∀ (переменные) (len : (Int → Int) → Int),
			(h_A1 : A1) → ... → цель := by
	Переменные пакета и len (неинтерпретированная длина массивов) связаны квантором всеобщности,
	поэтому теорема сильнее (или равна) общезначимости пакета: доказательство в Lean — доказательство
	пакета. Сорта: Int -> Int, Bool -> Prop, ArrayIntInt -> Int → Int (select — применение,
	store — fun j => if j = i then v else a j). div/mod — только на положительную константу:
	Int./ и % в Lean (ediv/emod) совпадают с div/mod SMT-LIB при ненулевом делителе; деление
	на 0 в SMT не задано. Равенство булевых — ↔. Гипотезы идут в порядке имён (по группам
	assumptions, lemmas, axioms), чтобы ключ кэша Lean (sha256 текста) не зависел от порядка
	JSON. Непереводимое — отказ (err). *)

	IMPORT ObvStr, ObvMap, F := ObvFol, Pk := ObvPacket, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Builder = ObvStr.Builder;
		Map = ObvMap.Map;

		Tr = POINTER TO RECORD
			err: Str;
			fresh: INTEGER;
			usesLen: BOOLEAN;
			used: Map	(* занятые имена Lean *)
		END;

	PROCEDURE (t: Tr) Fail (IN a, b: ARRAY OF CHAR), NEW;
		VAR s: Builder;
	BEGIN
		IF t.err = NIL THEN s := ObvStr.NewBuilder(); s.Add(a); s.Add(b); t.err := s.Done() END
	END Fail;

	PROCEDURE LeanSort (sort: Str): Str;
	BEGIN
		IF sort^ = "Int" THEN RETURN ObvStr.New("Int")
		ELSIF sort^ = "Bool" THEN RETURN ObvStr.New("Prop")
		ELSIF sort^ = "ArrayIntInt" THEN RETURN ObvStr.New("Int -> Int")
		END;
		RETURN NIL
	END LeanSort;

	PROCEDURE (t: Tr) Fresh (IN base: ARRAY OF CHAR): Str, NEW;
	(* новое имя Lean: base, иначе base_N *)
		VAR s: Builder; name: Str; n: INTEGER;
	BEGIN
		name := ObvStr.New(base); n := 1;
		WHILE t.used.Has(name^) DO
			s := ObvStr.NewBuilder(); s.Add(base); s.Char("_"); s.Int(n); name := s.Done(); INC(n)
		END;
		t.used.Put(name^, NIL);
		RETURN name
	END Fresh;

	PROCEDURE Int (x: LONGINT; out: Builder);
	BEGIN
		IF x >= 0 THEN out.Int(x)
		ELSIF x = MIN(LONGINT) THEN out.Add("(-9223372036854775808 : Int)")
		ELSE out.Add("(-"); out.Int(-x); out.Char(")")
		END
	END Int;

	PROCEDURE (t: Tr) Term (e: F.Expr; names: Map; out: Builder), NEW;
		VAR i, n: INTEGER; name, op, v, j: Str; names2: Map;
	BEGIN
		IF t.err # NIL THEN RETURN END;
		WITH e: F.IntConst DO Int(e.value, out)
		| e: F.BoolConst DO IF e.value THEN out.Add("True") ELSE out.Add("False") END
		| e: F.Var DO
			v := F.GetS(names, e.name^);
			IF v = NIL THEN t.Fail("unbound variable in Lean translation: ", e.name^) ELSE out.AddStr(v) END
		| e: F.Quant DO
			IF LeanSort(e.var.sort) = NIL THEN t.Fail("unsupported sort in Lean translation: ", e.var.sort^); RETURN END;
			v := t.Fresh(F.Sanitized("q_", e.var.name^)^);
			names2 := F.CopyMap(names); F.PutS(names2, e.var.name^, v);
			out.Char("(");
			IF e.kind^ = "forall" THEN out.Add("forall ") ELSE out.Add("exists ") END;
			out.AddStr(v); out.Add(" : "); out.AddStr(LeanSort(e.var.sort)); out.Add(", ");
			t.Term(e.body, names2, out); out.Char(")")
		| e: F.App DO
			name := e.name; n := F.N(e.args);
			IF (name^ = "and") OR (name^ = "or") OR (name^ = "+") OR (name^ = "*") THEN
				IF n = 0 THEN
					IF name^ = "and" THEN out.Add("True") ELSIF name^ = "or" THEN out.Add("False")
					ELSE t.Fail("empty arithmetic operation ", name^)
					END;
					RETURN
				END;
				IF name^ = "and" THEN op := ObvStr.New(" /\ ") ELSIF name^ = "or" THEN op := ObvStr.New(" \/ ")
				ELSIF name^ = "+" THEN op := ObvStr.New(" + ") ELSE op := ObvStr.New(" * ")
				END;
				out.Char("(");
				FOR i := 0 TO n - 1 DO IF i > 0 THEN out.AddStr(op) END; t.Term(e.args[i], names, out) END;
				out.Char(")")
			ELSIF name^ = "not" THEN out.Add("(Not "); t.Term(e.args[0], names, out); out.Char(")")
			ELSIF name^ = "=>" THEN
				out.Char("("); t.Term(e.args[0], names, out); out.Add(" -> "); t.Term(e.args[1], names, out); out.Char(")")
			ELSIF (name^ = "=") OR (name^ = "<") OR (name^ = "<=") OR (name^ = ">") OR (name^ = ">=") THEN
				IF name^ = "=" THEN
					IF e.args[0].sort^ = "Bool" THEN op := ObvStr.New(" <-> ") ELSE op := ObvStr.New(" = ") END
				ELSIF name^ = "<=" THEN op := ObvStr.New(" <= ")
				ELSIF name^ = ">=" THEN op := ObvStr.New(" >= ")
				ELSE op := F.Cat(" ", name^, " ", "")
				END;
				out.Char("("); t.Term(e.args[0], names, out); out.AddStr(op); t.Term(e.args[1], names, out); out.Char(")")
			ELSIF name^ = "-" THEN
				IF n = 1 THEN out.Add("(-"); t.Term(e.args[0], names, out); out.Char(")")
				ELSE out.Char("("); t.Term(e.args[0], names, out); out.Add(" - "); t.Term(e.args[1], names, out); out.Char(")")
				END
			ELSIF (name^ = "div") OR (name^ = "mod") THEN
				IF ~(e.args[1] IS F.IntConst) OR (e.args[1](F.IntConst).value <= 0) THEN
					t.Fail("div/mod by a non-constant or non-positive divisor is not translated to Lean: ", F.ExprStr(e)^); RETURN
				END;
				out.Char("("); t.Term(e.args[0], names, out);
				IF name^ = "div" THEN out.Add(" / ") ELSE out.Add(" % ") END;
				t.Term(e.args[1], names, out); out.Char(")")
			ELSIF name^ = "select" THEN
				out.Char("("); t.Term(e.args[0], names, out); out.Char(" "); t.Term(e.args[1], names, out); out.Char(")")
			ELSIF name^ = "store" THEN
				j := t.Fresh("j"); t.used.Put(j^, NIL);
				out.Add("(fun "); out.AddStr(j); out.Add(" : Int => if "); out.AddStr(j); out.Add(" = ");
				t.Term(e.args[1], names, out); out.Add(" then "); t.Term(e.args[2], names, out);
				out.Add(" else "); t.Term(e.args[0], names, out); out.Char(" "); out.AddStr(j); out.Char(")")
			ELSIF name^ = "len" THEN
				t.usesLen := TRUE; out.Add("(len "); t.Term(e.args[0], names, out); out.Char(")")
			ELSE t.Fail("function is not translated to Lean: ", name^)
			END
		END
	END Term;

	PROCEDURE SortedKeys (m: Map): A.Names;
		VAR l: A.Names; j, i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; s: Str;
	BEGIN
		l := A.NewNames();
		FOR j := 0 TO m.Slots() - 1 DO IF m.At(j, k, v, x) THEN l.Add(ObvStr.New(k^)) END END;
		FOR i := 1 TO l.len - 1 DO	(* вставками *)
			s := l.Get(i); j := i - 1;
			WHILE (j >= 0) & (l.Get(j)^ > s^) DO l.Set(j + 1, l.Get(j)); DEC(j) END;
			l.Set(j + 1, s)
		END;
		RETURN l
	END SortedKeys;

	PROCEDURE (t: Tr) Hyps (group: Map; defs: Map; names: Map; out: Builder), NEW;
		VAR keys: A.Names; i: INTEGER; e: F.Expr; h: Str;
	BEGIN
		keys := SortedKeys(group);
		FOR i := 0 TO keys.len - 1 DO
			e := F.Unfold(group.Get(keys.Get(i)^)(F.Expr), defs);
			IF e = NIL THEN t.Fail("cannot unfold ", keys.Get(i)^); RETURN END;
			h := t.Fresh(F.Sanitized("h_", keys.Get(i)^)^);
			out.Add("    ("); out.AddStr(h); out.Add(" : "); t.Term(e, names, out); out.Add(") ->"); out.Char(0AX)
		END
	END Hyps;

	PROCEDURE Translate* (p: Pk.Packet; IN name: ARRAY OF CHAR; OUT err: Str): Str;
	(** текст Lean до «:= by» включительно; NIL — отказ (err). Пакет должен пройти Validate *)
		VAR t: Tr; defs, names: Map; body, out: Builder; keys: A.Names; i: INTEGER; v, srt: Str; g: F.Expr;
	BEGIN
		err := NIL;
		defs := p.Validate();
		IF defs = NIL THEN err := F.errMsg; F.Clear; IF err = NIL THEN err := ObvStr.New("invalid packet") END; RETURN NIL END;
		NEW(t); t.err := NIL; t.fresh := 0; t.usesLen := FALSE; t.used := ObvMap.New();
		t.used.Put(name, NIL); t.used.Put("len", NIL);
		names := ObvMap.New();
		out := ObvStr.NewBuilder();
		keys := SortedKeys(p.variables);
		body := ObvStr.NewBuilder();
		FOR i := 0 TO keys.len - 1 DO
			srt := LeanSort(F.GetS(p.variables, keys.Get(i)^));
			IF srt = NIL THEN t.Fail("unsupported sort of variable ", keys.Get(i)^)
			ELSE
				v := t.Fresh(F.Sanitized("v_", keys.Get(i)^)^); F.PutS(names, keys.Get(i)^, v);
				out.Add(" ("); out.AddStr(v); out.Add(" : "); out.AddStr(srt); out.Char(")")
			END
		END;
		t.Hyps(p.assumptions, defs, names, body); t.Hyps(p.lemmas, defs, names, body); t.Hyps(p.axioms, defs, names, body);
		g := F.Unfold(p.goal, defs);
		IF g = NIL THEN t.Fail("cannot unfold the goal", "") END;
		body.Add("    "); t.Term(g, names, body);
		IF ~F.Ok() THEN t.Fail("", F.errMsg^); F.Clear END;
		IF t.err # NIL THEN err := t.err; RETURN NIL END;
		IF t.usesLen THEN out.Add(" (len : (Int -> Int) -> Int)") END;
		v := out.Done();
		out := ObvStr.NewBuilder();
		out.Add("set_option autoImplicit false"); out.Char(0AX);
		out.Add("set_option maxHeartbeats 400000"); out.Char(0AX);
		out.Add("set_option linter.unusedVariables false"); out.Char(0AX);
		out.Add("open Classical"); out.Char(0AX); out.Char(0AX);
		out.Add("theorem "); out.Add(name); out.Add(" :");
		IF v^ # "" THEN out.Add(" forall"); out.AddStr(v); out.Char(",") END;
		out.Char(0AX); out.AddStr(body.Done()); out.Add(" := by"); out.Char(0AX);
		RETURN out.Done()
	END Translate;

END ObvFolLean.
