MODULE ObvSafety;
(** Отчёт режима --safety (safety.py): находки (обязательства одной проверки с
	разных итераций сливаются), конкретные входы из модели z3 (get-value),
	драйвер Oberon-07 и подтверждение через OBNC во временном каталоге:
	CONFIRMED — ловушка или падение; NOT REPRODUCED — драйвер прошёл чисто,
	поймал другое место или не уложился в срок; DRIVER FAILED — драйвер не
	построен. Драйвер собирается с CFLAGS -ftrapv (переполнение INTEGER — abort).
	OBNC и драйвер запускаются через /bin/sh (ObvProc), вывод — в файлы каталога.
	Отступления (ADR 0009): входы-указатели на объекты кучи не восстанавливаются
	(находка без контрпримера), массивы записей — как в Python (без контрпримера). *)

	IMPORT ObvStr, ObvMap, ObvBuf, ObvProc, ObvJsonIo, A := ObvAst, T := ObvTypes, C := ObvSemCore, Sm := ObvSema,
		X := ObvSexp, S := ObvSmt, V := ObvVc, ObvO7Parse, ObvErrors;

	CONST
		confirmed* = "CONFIRMED"; notReproduced* = "NOT REPRODUCED"; driverFailed* = "DRIVER FAILED";
		maxDriverArray = 4096;
		cInt = 0; cBool = 1; cBv = 2; cText = 3;
		sentinel = "@@obv-safety";

	TYPE
		Str = ObvStr.Str;
		Builder = ObvStr.Builder;
		Names = A.Names;

		CVal* = POINTER TO RECORD kind: INTEGER; i: LONGINT; s: Str END;	(* значение модели *)
		CArr = POINTER TO RECORD elems: A.List END;	(* of CVal *)
		CRec = POINTER TO RECORD fields: ObvMap.Map END;

		Cex* = POINTER TO RECORD
			inputs: A.List;	(* of V.Input *)
			values: A.List;	(* параллельно inputs: CVal | CArr | CRec | NIL *)
			exact-: BOOLEAN
		END;

		Finding* = POINTER TO RECORD
			rep-: V.Report;
			kind-, label-: Str;
			line-, col-: INTEGER;
			status-: INTEGER;
			ob-: V.Obligation;
			reason-: Str;
			candidate-: BOOLEAN;
			cex-: Cex;
			confStatus-, confDetail-: Str
		END;

		Confirmer = POINTER TO RECORD
			module, dir: Str;
			counter: INTEGER;
			ok: BOOLEAN
		END;

	(* --- общее ------------------------------------------------------------ *)

	PROCEDURE New (IN s: ARRAY OF CHAR): Str;
	BEGIN
		RETURN ObvStr.New(s)
	END New;

	PROCEDURE Prefix (IN s, p: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (p[i] # 0X) & (s[i] = p[i]) DO INC(i) END;
		RETURN p[i] = 0X
	END Prefix;

	PROCEDURE Find (IN s, p: ARRAY OF CHAR): INTEGER;
		VAR i, j: INTEGER;
	BEGIN
		i := 0;
		WHILE s[i] # 0X DO
			j := 0; WHILE (p[j] # 0X) & (s[i + j] = p[j]) DO INC(j) END;
			IF p[j] = 0X THEN RETURN i END;
			INC(i)
		END;
		RETURN -1
	END Find;

	PROCEDURE RFind (IN s, p: ARRAY OF CHAR): INTEGER;
		VAR i, r: INTEGER;
	BEGIN
		r := -1; i := Find(s, p);
		WHILE i >= 0 DO r := i; i := Find(ObvStr.Sub(s, r + 1, ObvStr.Len(s) - r - 1)^, p); IF i >= 0 THEN i := i + r + 1 END END;
		RETURN r
	END RFind;

	PROCEDURE KindText (IN kind: ARRAY OF CHAR; label: Str): Str;
	(* _KIND_TEXT *)
		VAR t: ARRAY 96 OF CHAR;
	BEGIN
		IF kind = "bounds" THEN t := "array index out of bounds"
		ELSIF kind = "overflow" THEN t := "INTEGER overflow"
		ELSIF kind = "division" THEN t := "division by zero"
		ELSIF (kind = "chr_range") & (T.charMax > 255) THEN t := "CHR argument out of 0..65535"
		ELSIF kind = "chr_range" THEN t := "CHR argument out of 0..255"
		ELSIF kind = "shift" THEN t := "shift count out of 0..31"
		ELSIF kind = "assert" THEN t := "ASSERT may fail"
		ELSIF kind = "case_exhaustive" THEN t := "CASE without matching label"
		ELSIF kind = "precondition" THEN t := "precondition of callee"
		ELSIF kind = "termination" THEN t := "loop termination"
		ELSIF kind = "loop_variant" THEN t := "loop variant (decreases)"
		ELSIF kind = "recursion_termination" THEN t := "recursion termination"
		ELSIF kind = "recursion_variant" THEN t := "recursion measure (decreases)"
		ELSIF kind = "nil" THEN t := "NIL dereference"
		ELSIF kind = "type_guard" THEN t := "type guard may fail"
		ELSIF kind = "set_range" THEN t := "set element out of 0..31"
		ELSIF kind = "module_invariant" THEN t := "module invariant not re-established"
		ELSIF kind = "array_copy" THEN t := "destination array too short for assignment"
		ELSIF kind = "proc_refinement" THEN t := "procedure does not refine the contract of its procedure type or of the method it overrides"
		ELSIF (kind = "narrowing") & (Find(label^, " in ") >= 0) THEN RETURN ObvStr.Sub(label^, 0, Find(label^, " in "))
		ELSE RETURN label
		END;
		RETURN New(t)
	END KindText;

	PROCEDURE TrapText (IN kind: ARRAY OF CHAR; OUT t: ARRAY OF CHAR);
	(* _TRAP_TEXT; "" — нет *)
	BEGIN
		IF kind = "bounds" THEN t := "array index out of bounds"
		ELSIF kind = "array_copy" THEN t := "destination array too short"
		ELSIF kind = "nil" THEN t := "nil pointer dereference"
		ELSIF kind = "type_guard" THEN t := "type guard failure"
		ELSIF kind = "assert" THEN t := "assertion failure"
		ELSIF kind = "case_exhaustive" THEN t := "unmatched expression in case statement"
		ELSE t := ""
		END
	END TrapText;

	(* --- значения модели ---------------------------------------------------- *)

	PROCEDURE IsDigits (IN s: ARRAY OF CHAR; from: INTEGER): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := from; IF s[i] = 0X THEN RETURN FALSE END;
		WHILE s[i] # 0X DO IF (s[i] < "0") OR (s[i] > "9") THEN RETURN FALSE END; INC(i) END;
		RETURN TRUE
	END IsDigits;

	PROCEDURE Num (IN s: ARRAY OF CHAR; from, base: INTEGER): LONGINT;
		VAR i: INTEGER; x: LONGINT; d: INTEGER;
	BEGIN
		x := 0; i := from;
		WHILE s[i] # 0X DO
			IF (s[i] >= "0") & (s[i] <= "9") THEN d := ORD(s[i]) - ORD("0")
			ELSIF (CAP(s[i]) >= "A") & (CAP(s[i]) <= "F") THEN d := ORD(CAP(s[i])) - ORD("A") + 10
			ELSE RETURN x
			END;
			x := x * base + d; INC(i)
		END;
		RETURN x
	END Num;

	PROCEDURE ParseValue (n: X.Node): CVal;
	(* _parse_value *)
		VAR c: CVal; t: Str;
	BEGIN
		NEW(c); c.kind := cText; c.s := X.ToStr(n); t := c.s;
		IF t^ = "true" THEN c.kind := cBool; c.i := 1
		ELSIF t^ = "false" THEN c.kind := cBool; c.i := 0
		ELSIF IsDigits(t^, 0) THEN c.kind := cInt; c.i := Num(t^, 0, 10)
		ELSIF (t[0] = "-") & IsDigits(t^, 1) THEN c.kind := cInt; c.i := -Num(t^, 1, 10)
		ELSIF (n.atom = NIL) & (n.kids.len = 2) & n.Kid(0).Is("-") & (n.Kid(1).atom # NIL) & IsDigits(n.Kid(1).atom^, 0) THEN
			c.kind := cInt; c.i := -Num(n.Kid(1).atom^, 0, 10)
		ELSIF Prefix(t^, "#x") THEN c.kind := cBv; c.i := Num(t^, 2, 16)
		ELSIF Prefix(t^, "#b") THEN c.kind := cBv; c.i := Num(t^, 2, 2)
		ELSIF (n.atom = NIL) & (n.kids.len = 3) & n.Kid(0).Is("_") & (n.Kid(1).atom # NIL) & Prefix(n.Kid(1).atom^, "bv") THEN
			c.kind := cBv; c.i := Num(n.Kid(1).atom^, 2, 10)
		END;
		RETURN c
	END ParseValue;

	PROCEDURE Norm (t: Str): Str;
		VAR n: X.Node;
	BEGIN
		n := X.ParseOne(t^); IF n = NIL THEN RETURN t END;
		RETURN X.ToStr(n)
	END Norm;

	PROCEDURE BigText (n: INTEGER): LONGINT;
	(* мера работы текста запроса/модели get-value длины n сверх Sub: построение запроса (просмотры текста в
		ObvSmt.Query) и разбор модели растут быстрее длины (замер Async_dev/Mod/Poller.cp, sweep_2026-12-26.md,
		исправления: 1,6 Мб запроса + 0,5 Мб модели — около 16 с при 0,4 с в мере); n * n / 10^4 символов *)
	BEGIN
		RETURN LONG(n) * (n DIV 10000)
	END BigText;

	PROCEDURE GetValues (solver: S.Solver; b: S.SmtBuilder; asm: Names; goal: Str; terms: Names): ObvMap.Map;
	(* _get_values: выполнимый запрос и (get-value ...); NIL — не sat *)
		VAR all: Names; i, j, k: INTEGER; q, lb: Builder; text, qt: Str; nodes: A.List; n, pair: X.Node; out: ObvMap.Map; st: INTEGER;
	BEGIN
		IF terms.len = 0 THEN terms := A.NewNames(); terms.Add(New("true")) END;
		all := A.NewNames();
		FOR i := 0 TO asm.len - 1 DO all.Add(asm.Get(i)) END;
		FOR i := 0 TO terms.len - 1 DO all.Add(S.App("=", terms.Get(i), terms.Get(i))) END;
		q := ObvStr.NewBuilder(); q.AddStr(b.Query(all, goal, solver.timeoutMs)); q.Add("(get-value (");
		FOR i := 0 TO terms.len - 1 DO IF i > 0 THEN q.Char(" ") END; q.AddStr(terms.Get(i)) END;
		q.Add("))"); q.Char(0AX);
		qt := q.Done(); IF V.traceWork THEN lb := ObvStr.NewBuilder(); lb.Int(ObvStr.Len(qt^)); lb.Char(" "); lb.Int(all.len); V.Trace("gv-run", lb.Done()^) END;
		ObvStr.Charge(BigText(ObvStr.Len(qt^)));
		st := solver.RunText(qt, text); ObvStr.Charge(BigText(ObvStr.Len(text^))); IF V.traceWork THEN lb := ObvStr.NewBuilder(); lb.Int(ObvStr.Len(text^)); V.Trace("gv-ran", lb.Done()^) END;
		IF st # S.failed THEN RETURN NIL END;
		i := 0; WHILE (text[i] # 0X) & (text[i] # 0AX) DO INC(i) END;
		nodes := X.Parse(ObvStr.Sub(text^, i, ObvStr.Len(text^) - i)^);
		out := ObvMap.New();
		FOR j := 0 TO nodes.len - 1 DO
			n := nodes.Get(j)(X.Node);
			IF n.atom = NIL THEN
				FOR k := 0 TO n.kids.len - 1 DO
					pair := n.Kid(k);
					IF (pair.atom = NIL) & (pair.kids.len = 2) THEN out.Put(X.ToStr(pair.Kid(0))^, ParseValue(pair.Kid(1))) END
				END
			END
		END;
		RETURN out
	END GetValues;

	PROCEDURE Lookup (vals: ObvMap.Map; term: Str): CVal;
	(* values.get(term, _parse_value(term)) *)
		VAR x: ANYPTR;
	BEGIN
		x := vals.Get(Norm(term)^);
		IF x # NIL THEN RETURN x(CVal) END;
		RETURN ParseValue(X.ParseOne(term^))
	END Lookup;

	PROCEDURE ScalarTerms (val: V.Value; out: Names);
		VAR fl: A.List; i: INTEGER; x: ANYPTR;
	BEGIN
		WITH val: V.Scalar DO out.Add(val.term)
		| val: V.ArrVal DO IF val.cols = NIL THEN out.Add(val.length) END
		| val: V.RecVal DO
			fl := V.AllFieldsOf(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO x := val.fields.Get(fl.Get(i)(T.Field).name^); IF x # NIL THEN ScalarTerms(x(V.Value), out) END END
		ELSE
		END
	END ScalarTerms;

	PROCEDURE HasRecArr (val: V.Value): BOOLEAN;
		VAR fl: A.List; i: INTEGER; x: ANYPTR;
	BEGIN
		WITH val: V.ArrVal DO RETURN val.cols # NIL
		| val: V.RecVal DO
			fl := V.AllFieldsOf(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO x := val.fields.Get(fl.Get(i)(T.Field).name^); IF (x # NIL) & HasRecArr(x(V.Value)) THEN RETURN TRUE END END;
			RETURN FALSE
		ELSE RETURN FALSE
		END
	END HasRecArr;

	PROCEDURE Arrays (val: V.Value; out: A.List);
		VAR fl: A.List; i: INTEGER; x: ANYPTR;
	BEGIN
		WITH val: V.ArrVal DO out.Add(val)
		| val: V.RecVal DO
			fl := V.AllFieldsOf(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO x := val.fields.Get(fl.Get(i)(T.Field).name^); IF x # NIL THEN Arrays(x(V.Value), out) END END
		ELSE
		END
	END Arrays;

	PROCEDURE PointerTerms (val: V.Value; out: Names);
		VAR fl: A.List; i: INTEGER; x: ANYPTR;
	BEGIN
		WITH val: V.Scalar DO IF val.type IS T.Pointer THEN out.Add(val.term) END
		| val: V.RecVal DO
			fl := V.AllFieldsOf(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO x := val.fields.Get(fl.Get(i)(T.Field).name^); IF x # NIL THEN PointerTerms(x(V.Value), out) END END
		ELSE
		END
	END PointerTerms;

	PROCEDURE IntLit (x: LONGINT): Str;
		VAR b: Builder;
	BEGIN
		RETURN S.Int(x)
	END IntLit;

	PROCEDURE Build (val: V.Value; vals: ObvMap.Map): ANYPTR;
		VAR n: CVal; arr: CArr; rec: CRec; k: INTEGER; b: Builder; fl: A.List; i: INTEGER; x, y: ANYPTR; c: CVal;
	BEGIN
		WITH val: V.Scalar DO RETURN Lookup(vals, val.term)
		| val: V.ArrVal DO
			NEW(arr); arr.elems := A.NewList();
			n := Lookup(vals, val.length);
			IF n.kind = cInt THEN
				FOR k := 0 TO SHORT(n.i) - 1 DO
					IF k < maxDriverArray THEN
						b := ObvStr.NewBuilder(); b.Add("(select "); b.AddStr(val.term); b.Char(" "); b.Int(k); b.Char(")");
						x := vals.Get(Norm(b.Done())^);
						IF x = NIL THEN NEW(c); c.kind := cInt; c.i := 0; x := c END;
						arr.elems.Add(x)
					END
				END
			END;
			RETURN arr
		| val: V.RecVal DO
			NEW(rec); rec.fields := ObvMap.New();
			fl := V.AllFieldsOf(val.type(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				x := val.fields.Get(fl.Get(i)(T.Field).name^);
				IF x # NIL THEN y := Build(x(V.Value), vals); IF y # NIL THEN rec.fields.Put(fl.Get(i)(T.Field).name^, y) END END
			END;
			RETURN rec
		ELSE RETURN NIL
		END
	END Build;

	PROCEDURE ConcreteCex (solver: S.Solver; rep: V.Report; o: V.Obligation): Cex;
	(* concrete_counterexample *)
		VAR asm, scalars, lengths, bounded, pinned, elems, sel, ptrs: Names; arrays: A.List; i, j, k, bound: INTEGER; in: V.Input;
			vals, all: ObvMap.Map; arr: V.ArrVal; n: CVal; b: Builder; t: Str; lit: LONGINT; cex: Cex; ek: INTEGER;
	BEGIN
		IF rep.builder = NIL THEN RETURN NIL END;
		IF o.status = S.failed THEN
			asm := A.NewNames(); FOR i := 0 TO o.asm.len - 1 DO asm.Add(o.asm.Get(i)) END;
			sel := rep.builder.UsedAbstractions(o.asm, o.goal);
			FOR i := 0 TO sel.len - 1 DO asm.Add(S.Not(sel.Get(i))) END
		ELSE asm := o.asm
		END;
		arrays := A.NewList(); scalars := A.NewNames();
		FOR i := 0 TO rep.inputs.len - 1 DO IF HasRecArr(rep.inputs.Get(i)(V.Input).value) THEN RETURN NIL END END;
		FOR i := 0 TO rep.inputs.len - 1 DO
			in := rep.inputs.Get(i)(V.Input); Arrays(in.value, arrays); ScalarTerms(in.value, scalars)
		END;
		lengths := A.NewNames();
		FOR i := 0 TO arrays.len - 1 DO
			arr := arrays.Get(i)(V.ArrVal); IF ~S.LiteralInt(arr.length, lit) THEN lengths.Add(arr.length) END
		END;
		vals := NIL; bound := 0;
		WHILE (vals = NIL) & (bound < 3) DO
			bounded := A.NewNames(); FOR i := 0 TO asm.len - 1 DO bounded.Add(asm.Get(i)) END;
			IF bound < 2 THEN
				FOR i := 0 TO lengths.len - 1 DO
					b := ObvStr.NewBuilder(); b.Add("(<= "); b.AddStr(lengths.Get(i)); IF bound = 0 THEN b.Add(" 8)") ELSE b.Add(" 64)") END;
					bounded.Add(b.Done())
				END
			END;
			vals := GetValues(solver, rep.builder, bounded, o.goal, scalars);
			INC(bound)
		END;
		IF vals = NIL THEN RETURN NIL END;
		pinned := bounded; elems := A.NewNames();
		FOR i := 0 TO arrays.len - 1 DO
			arr := arrays.Get(i)(V.ArrVal);
			n := Lookup(vals, arr.length);
			IF n.kind = cInt THEN
				IF vals.Has(Norm(arr.length)^) THEN pinned.Add(S.App("=", arr.length, S.Int(n.i))) END;
				ek := arr.type(T.Array).elem.kind;
				FOR k := 0 TO SHORT(n.i) - 1 DO
					IF k < maxDriverArray THEN
						b := ObvStr.NewBuilder(); b.Add("(select "); b.AddStr(arr.term); b.Char(" "); b.Int(k); b.Char(")"); t := b.Done();
						elems.Add(t);
						IF ek = T.char THEN pinned.Add(S.And2(S.App("<=", New("0"), t), S.App("<=", t, New("255"))))
						ELSIF (ek = T.int) & ~(arr.type(T.Array).elem IS T.Pointer) THEN
							pinned.Add(S.And2(S.App("<=", S.Int(-2147483648), t), S.App("<=", t, New("2147483647"))))
						END
					END
				END
			END
		END;
		FOR i := 0 TO elems.len - 1 DO scalars.Add(elems.Get(i)) END;
		all := NIL;
		IF (rep.tagEntry # NIL) & (rep.tagEntry^ # "0") THEN
			(* куча входов не восстанавливается (ниже): сначала — входы-указатели NIL, если так контрпример есть *)
			ptrs := A.NewNames();
			FOR i := 0 TO rep.inputs.len - 1 DO PointerTerms(rep.inputs.Get(i)(V.Input).value, ptrs) END;
			IF ptrs.len > 0 THEN
				bounded := A.NewNames(); FOR i := 0 TO pinned.len - 1 DO bounded.Add(pinned.Get(i)) END;
				FOR i := 0 TO ptrs.len - 1 DO bounded.Add(S.App("=", ptrs.Get(i), New("0"))) END;
				all := GetValues(solver, rep.builder, bounded, o.goal, scalars)
			END
		END;
		IF all = NIL THEN all := GetValues(solver, rep.builder, pinned, o.goal, scalars) END;
		IF all = NIL THEN RETURN NIL END;
		NEW(cex); cex.inputs := rep.inputs; cex.values := A.NewList(); cex.exact := o.status = S.failed;
		ptrs := A.NewNames();
		FOR i := 0 TO rep.inputs.len - 1 DO
			in := rep.inputs.Get(i)(V.Input);
			cex.values.Add(Build(in.value, all));
			PointerTerms(in.value, ptrs)
		END;
		(* куча: объекты, достижимые из входов, не восстанавливаются (ADR 0009) *)
		IF (rep.tagEntry # NIL) & (rep.tagEntry^ # "0") THEN
			FOR i := 0 TO ptrs.len - 1 DO
				n := Lookup(all, ptrs.Get(i));
				IF (n.kind = cInt) & (n.i # 0) THEN RETURN NIL END
			END
		END;
		RETURN cex
	END ConcreteCex;

	(* --- печать значений ---------------------------------------------------- *)

	PROCEDURE HexX (b: Builder; x: LONGINT);
	(* f"0{code:X}X" *)
	BEGIN
		b.Char("0"); b.Hex(x, FALSE, 1); b.Char("X")
	END HexX;

	PROCEDURE CharText (c: CVal; b: Builder);
	BEGIN
		IF c.kind # cInt THEN b.AddStr(c.s); RETURN END;
		IF (c.i >= 32) & (c.i < 127) & (c.i # ORD('"')) THEN b.Char('"'); b.Char(CHR(c.i)); b.Char('"') ELSE HexX(b, c.i) END
	END CharText;

	PROCEDURE SetText (c: CVal; b: Builder);
		VAR k: INTEGER; first: BOOLEAN;
	BEGIN
		IF (c.kind # cInt) & (c.kind # cBv) THEN b.AddStr(c.s); RETURN END;
		b.Char("{"); first := TRUE;
		FOR k := 0 TO 31 DO
			IF ODD(c.i DIV ASH(LONG(1), k)) THEN IF ~first THEN b.Add(", ") END; first := FALSE; b.Int(k) END
		END;
		b.Char("}")
	END SetText;

	PROCEDURE Scalar (c: CVal; b: Builder);
	BEGIN
		IF c.kind = cBool THEN IF c.i # 0 THEN b.Add("True") ELSE b.Add("False") END
		ELSIF (c.kind = cInt) OR (c.kind = cBv) THEN b.Int(c.i)
		ELSE b.AddStr(c.s)
		END
	END Scalar;

	PROCEDURE FormatValue (t: T.Type; x: ANYPTR; b: Builder);
		VAR c: CVal; arr: CArr; i, lim: INTEGER; fl: A.List; f: T.Field; el: T.Type;
	BEGIN
		IF x = NIL THEN b.Add("None"); RETURN END;
		IF t IS T.Pointer THEN
			c := x(CVal);
			IF (c.kind = cInt) & (c.i = 0) THEN b.Add("NIL") ELSE b.Add("<object @"); Scalar(c, b); b.Char(">") END
		ELSIF (t IS T.Prim) & (x IS CVal) THEN
			c := x(CVal);
			IF t.kind = T.set THEN SetText(c, b)
			ELSIF t.kind = T.char THEN CharText(c, b)
			ELSIF t.kind = T.bool THEN IF (c.kind = cBool) & (c.i # 0) THEN b.Add("TRUE") ELSE b.Add("FALSE") END
			ELSE Scalar(c, b)
			END
		ELSIF (t IS T.Array) & (x IS CArr) THEN
			arr := x(CArr); el := t(T.Array).elem; lim := arr.elems.len; IF lim > 40 THEN lim := 40 END;
			IF T.IsPrimKind(el, T.char) THEN
				b.Add("ARRAY "); b.Int(arr.elems.len); b.Add(' OF CHAR "');
				FOR i := 0 TO lim - 1 DO
					c := arr.elems.Get(i)(CVal);
					IF (c.kind = cInt) & (c.i >= 32) & (c.i < 127) & (c.i # ORD('"')) & (c.i # ORD("\")) THEN b.Char(CHR(c.i))
					ELSIF c.kind = cInt THEN b.Char("<"); b.Hex(c.i, FALSE, 1); b.Add("X>")
					ELSE b.Char("<"); b.AddStr(c.s); b.Char(">")
					END
				END;
				IF arr.elems.len > 40 THEN b.Add("...("); b.Int(arr.elems.len - 40); b.Add(" more)") END;
				b.Char('"')
			ELSE
				b.Add("ARRAY "); b.Int(arr.elems.len); b.Add(" OF ");
				IF el.name # NIL THEN b.AddStr(el.name) ELSE T.Ref(el, b) END;
				b.Add(" [");
				FOR i := 0 TO lim - 1 DO IF i > 0 THEN b.Add(", ") END; FormatValue(el, arr.elems.Get(i), b) END;
				IF arr.elems.len > 40 THEN b.Add(", ...("); b.Int(arr.elems.len - 40); b.Add(" more)") END;
				b.Char("]")
			END
		ELSIF (t IS T.Record) & (x IS CRec) THEN
			fl := V.AllFieldsOf(t(T.Record)); b.Char("{");
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field); IF i > 0 THEN b.Add(", ") END;
				b.AddStr(f.name); b.Add(": "); FormatValue(f.type, x(CRec).fields.Get(f.name^), b)
			END;
			b.Char("}")
		ELSIF x IS CVal THEN Scalar(x(CVal), b)
		ELSE b.Add("?")
		END
	END FormatValue;

	PROCEDURE FormatInputs (cex: Cex; b: Builder);
		VAR i: INTEGER; in: V.Input;
	BEGIN
		IF cex.inputs.len = 0 THEN b.Add("(no inputs)"); RETURN END;
		FOR i := 0 TO cex.inputs.len - 1 DO
			in := cex.inputs.Get(i)(V.Input);
			IF i > 0 THEN b.Add("; ") END;
			IF ~in.isParam THEN b.Add("module variable ") END;
			b.AddStr(in.name); b.Add(" = "); FormatValue(in.type, cex.values.Get(i), b)
		END
	END FormatInputs;

	(* --- драйвер ------------------------------------------------------------ *)

	PROCEDURE DErr (VAR err: Str; IN msg: ARRAY OF CHAR);
	BEGIN
		IF err = NIL THEN err := New(msg) END
	END DErr;

	PROCEDURE ScalarLit (t: T.Type; x: ANYPTR; b: Builder; VAR err: Str);
	(* _scalar_lit / _int_lit *)
		VAR c: CVal;
	BEGIN
		IF (x = NIL) OR ~(x IS CVal) THEN DErr(err, "no concrete scalar value"); RETURN END;
		c := x(CVal);
		IF t.kind = T.set THEN
			IF (c.kind # cInt) & (c.kind # cBv) THEN DErr(err, "no concrete SET value"); RETURN END;
			SetText(c, b)
		ELSIF t.kind = T.real THEN
			IF c.kind = cInt THEN b.Int(c.i); b.Add(".0") ELSE DErr(err, "no concrete REAL value") END
		ELSIF t.kind = T.char THEN
			IF (c.kind # cInt) OR (c.i < 0) OR (c.i > 255) THEN DErr(err, "no concrete CHAR value"); RETURN END;
			HexX(b, c.i)
		ELSIF t.kind = T.bool THEN IF c.i # 0 THEN b.Add("TRUE") ELSE b.Add("FALSE") END
		ELSE
			IF (c.kind # cInt) THEN DErr(err, "no concrete integer value"); RETURN END;
			IF c.i = -2147483648 THEN b.Add("(-2147483647 - 1)") ELSE b.Int(c.i) END
		END
	END ScalarLit;

	PROCEDURE TypeName (types: ObvMap.Map; t: T.Type; OUT name: Str);
	(* _type_name: имя типа модуля (без импортированных) *)
		VAR keys: Names; i: INTEGER; x: ANYPTR;
	BEGIN
		name := NIL; keys := C.SortedKeys(types);
		FOR i := 0 TO keys.len - 1 DO
			IF Find(keys.Get(i)^, ".") < 0 THEN
				x := types.Get(keys.Get(i)^);
				IF (x = t) OR (x IS T.Array) & (t IS T.Array) & V.SameArrayType(x(T.Type), t) THEN
					IF name = NIL THEN name := ObvStr.New("Target."); name := C.Cat(name^, keys.Get(i)^) END
				END
			END
		END
	END TypeName;

	PROCEDURE Assign (target: Str; t: T.Type; x: ANYPTR; stmts: Names; VAR err: Str);
		VAR b: Builder; i: INTEGER; fl: A.List; f: T.Field; c: CVal;
	BEGIN
		IF t IS T.Pointer THEN
			c := x(CVal);
			IF (c.kind = cInt) & (c.i = 0) THEN stmts.Add(C.Cat(target^, " := NIL")) ELSE DErr(err, "pointer value is not a known object") END
		ELSIF t IS T.Prim THEN
			b := ObvStr.NewBuilder(); b.AddStr(target); b.Add(" := "); ScalarLit(t, x, b, err); stmts.Add(b.Done())
		ELSIF t IS T.Array THEN
			IF (x = NIL) OR ~(x IS CArr) THEN DErr(err, "no concrete array value"); RETURN END;
			FOR i := 0 TO x(CArr).elems.len - 1 DO
				b := ObvStr.NewBuilder(); b.AddStr(target); b.Char("["); b.Int(i); b.Add("] := ");
				ScalarLit(t(T.Array).elem, x(CArr).elems.Get(i), b, err); stmts.Add(b.Done())
			END
		ELSIF t IS T.Record THEN
			IF (x = NIL) OR ~(x IS CRec) THEN DErr(err, "no concrete record value"); RETURN END;
			fl := V.AllFieldsOf(t(T.Record));
			FOR i := 0 TO fl.len - 1 DO
				f := fl.Get(i)(T.Field);
				Assign(C.Cat3(target^, ".", f.name^), f.type, x(CRec).fields.Get(f.name^), stmts, err)
			END
		ELSE DErr(err, "unsupported input type")
		END
	END Assign;

	PROCEDURE GenerateDriver (module: Str; types: ObvMap.Map; rep: V.Report; cex: Cex; IN drv: ARRAY OF CHAR;
		OUT src: Str; OUT err: Str);
	(* generate_driver *)
		VAR decls, stmts, args, notes: Names; i: INTEGER; in: V.Input; var, name: Str; b: Builder; t: T.Type; x: ANYPTR;
			p: C.ProcInfo; call: Builder;
	BEGIN
		err := NIL; src := NIL;
		IF rep.moduleBody THEN
			b := ObvStr.NewBuilder(); b.Add("MODULE "); b.Add(drv); b.Add(";"); b.Char(0AX); b.Add("  IMPORT Target := "); b.AddStr(module);
			b.Char(";"); b.Char(0AX); b.Add("BEGIN"); b.Char(0AX); b.Add("  (* the module body runs when the module is imported *)");
			b.Char(0AX); b.Add("END "); b.Add(drv); b.Char("."); b.Char(0AX);
			src := b.Done(); RETURN
		END;
		decls := A.NewNames(); stmts := A.NewNames(); args := A.NewNames(); notes := A.NewNames();
		FOR i := 0 TO cex.inputs.len - 1 DO
			in := cex.inputs.Get(i)(V.Input); x := cex.values.Get(i); t := in.type;
			IF ~in.isParam THEN notes.Add(C.Cat3("module variable ", in.name^, " cannot be set by the driver"))
			ELSE
				b := ObvStr.NewBuilder(); b.Char("v"); b.Int(i); var := b.Done();
				IF t IS T.Pointer THEN
					TypeName(types, t, name); IF name = NIL THEN DErr(err, "parameter has an anonymous pointer type"); RETURN END;
					decls.Add(C.Cat3(var^, ": ", name^))
				ELSIF t IS T.Prim THEN decls.Add(C.Cat3(var^, ": ", t.name^))
				ELSIF t IS T.Array THEN
					IF t(T.Array).open THEN
						IF (x = NIL) OR ~(x IS CArr) OR (x(CArr).elems.len = 0) THEN DErr(err, "no concrete length for open array"); RETURN END;
						IF t(T.Array).elem IS T.Pointer THEN DErr(err, "open array of pointers as a parameter"); RETURN END;
						b := ObvStr.NewBuilder(); b.AddStr(var); b.Add(": ARRAY "); b.Int(x(CArr).elems.len); b.Add(" OF ");
						IF t(T.Array).elem.name # NIL THEN b.AddStr(t(T.Array).elem.name) ELSE DErr(err, "anonymous element type"); RETURN END;
						decls.Add(b.Done())
					ELSE
						TypeName(types, t, name); IF name = NIL THEN DErr(err, "parameter has an anonymous array type"); RETURN END;
						decls.Add(C.Cat3(var^, ": ", name^))
					END
				ELSIF t IS T.Record THEN
					TypeName(types, t, name); IF name = NIL THEN DErr(err, "parameter has an anonymous record type"); RETURN END;
					decls.Add(C.Cat3(var^, ": ", name^))
				ELSE DErr(err, "unsupported parameter type"); RETURN
				END;
				Assign(var, t, x, stmts, err); IF err # NIL THEN RETURN END;
				args.Add(var)
			END
		END;
		p := rep.proc;
		call := ObvStr.NewBuilder(); call.Add("Target."); call.AddStr(p.name);
		IF args.len > 0 THEN
			call.Char("(");
			FOR i := 0 TO args.len - 1 DO IF i > 0 THEN call.Add(", ") END; call.AddStr(args.Get(i)) END;
			call.Char(")")
		ELSIF p.ret # NIL THEN call.Add("()")
		END;
		IF p.ret # NIL THEN
			IF (p.ret IS T.Prim) THEN decls.Add(C.Cat("res: ", p.ret.name^))
			ELSE
				TypeName(types, p.ret, name); IF name = NIL THEN DErr(err, "function result has an anonymous type"); RETURN END;
				decls.Add(C.Cat("res: ", name^))
			END;
			stmts.Add(C.Cat("res := ", call.Done()^))
		ELSE stmts.Add(call.Done())
		END;
		b := ObvStr.NewBuilder();
		b.Add("MODULE "); b.Add(drv); b.Char(";"); b.Char(0AX); b.Add("  IMPORT Target := "); b.AddStr(module); b.Char(";"); b.Char(0AX);
		IF notes.len > 0 THEN
			b.Add("  (* "); FOR i := 0 TO notes.len - 1 DO IF i > 0 THEN b.Add("; ") END; b.AddStr(notes.Get(i)) END; b.Add(" *)"); b.Char(0AX)
		END;
		IF decls.len > 0 THEN
			b.Add("  VAR"); b.Char(0AX);
			FOR i := 0 TO decls.len - 1 DO b.Add("    "); b.AddStr(decls.Get(i)); b.Char(";"); b.Char(0AX) END
		END;
		b.Add("BEGIN"); b.Char(0AX);
		FOR i := 0 TO stmts.len - 1 DO b.Add("  "); b.AddStr(stmts.Get(i)); IF i < stmts.len - 1 THEN b.Char(";") END; b.Char(0AX) END;
		b.Add("END "); b.Add(drv); b.Char("."); b.Char(0AX);
		src := b.Done()
	END GenerateDriver;

	(* --- export_everything ---------------------------------------------------- *)

	PROCEDURE IsAlpha (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (CAP(ch) >= "A") & (CAP(ch) <= "Z")
	END IsAlpha;

	PROCEDURE IsAlnum (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN IsAlpha(ch) OR (ch >= "0") & (ch <= "9")
	END IsAlnum;

	PROCEDURE SplitLines (src: Str): Names;
		VAR l: Names; i, start: INTEGER;
	BEGIN
		l := A.NewNames(); start := 0; i := 0;
		WHILE src[i] # 0X DO
			IF src[i] = 0AX THEN l.Add(ObvStr.Sub(src^, start, i - start)); start := i + 1 END;
			INC(i)
		END;
		l.Add(ObvStr.Sub(src^, start, i - start));
		RETURN l
	END SplitLines;

	PROCEDURE Mark (lines: Names; marks: ObvMap.Map; line, col: INTEGER; proc: BOOLEAN);
	(* ident_end: позиция сразу после идентификатора; уже экспортированный (за ним звёздочка, но не конец комментария) — пропуск *)
		VAR t: Str; i, j: INTEGER; b: Builder;
	BEGIN
		IF (line < 1) OR (line > lines.len) THEN RETURN END;
		t := lines.Get(line - 1); i := col - 1;
		IF (i < 0) OR (i >= ObvStr.Len(t^)) THEN RETURN END;
		IF proc THEN
			IF ~Prefix(ObvStr.Sub(t^, i, ObvStr.Len(t^) - i)^, "PROCEDURE") THEN RETURN END;
			INC(i, 9); WHILE (t[i] = " ") OR (t[i] = 9X) DO INC(i) END
		END;
		IF ~IsAlpha(t[i]) THEN RETURN END;
		WHILE IsAlnum(t[i]) DO INC(i) END;
		j := i; WHILE (t[j] = " ") OR (t[j] = 9X) DO INC(j) END;
		IF (t[j] = "*") & (t[j + 1] # ")") THEN RETURN END;
		b := ObvStr.NewBuilder(); b.Int(line); b.Char(":"); b.Int(i);
		marks.PutInt(b.Done()^, line * 100000 + i)
	END Mark;

	PROCEDURE MarkFields (lines: Names; marks: ObvMap.Map; t: A.TypeExpr);
		VAR i: INTEGER; fd: A.FieldDecl;
	BEGIN
		WITH t: A.RecordType DO
			FOR i := 0 TO t.fields.len - 1 DO
				fd := t.fields.Get(i)(A.FieldDecl);
				IF ~fd.exported THEN Mark(lines, marks, fd.line, fd.col, FALSE) END;
				MarkFields(lines, marks, fd.type)
			END
		| t: A.PointerType DO IF t.target # NIL THEN MarkFields(lines, marks, t.target) END
		| t: A.ArrayType DO MarkFields(lines, marks, t.elem)
		ELSE
		END
	END MarkFields;

	PROCEDURE ExportEverything (src: Str): Str;
		VAR m: A.Module; err: ObvErrors.Error; lines: Names; marks: ObvMap.Map; i, j, n, line, pos: INTEGER; td: A.TypeDecl;
			pd: A.ProcDecl; keys: Names; codes: POINTER TO ARRAY OF LONGINT; x: LONGINT; tmp: LONGINT; t: Str; b: Builder;
	BEGIN
		ObvO7Parse.ParseInterface(src, m, err);
		IF err # NIL THEN RETURN src END;
		lines := SplitLines(src); marks := ObvMap.New();
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl);
			IF ~td.exported THEN Mark(lines, marks, td.line, td.col, FALSE) END;
			MarkFields(lines, marks, td.type)
		END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF ~pd.exported THEN Mark(lines, marks, pd.line, pd.col, TRUE) END
		END;
		keys := C.Keys(marks); n := keys.len; NEW(codes, n + 1);
		FOR i := 0 TO n - 1 DO IF marks.GetInt(keys.Get(i)^, x) THEN codes[i] := x END END;
		FOR i := 0 TO n - 1 DO FOR j := i + 1 TO n - 1 DO IF codes[j] > codes[i] THEN tmp := codes[i]; codes[i] := codes[j]; codes[j] := tmp END END END;
		FOR i := 0 TO n - 1 DO
			line := SHORT(codes[i] DIV 100000); pos := SHORT(codes[i] MOD 100000);
			t := lines.Get(line - 1);
			b := ObvStr.NewBuilder(); b.AddStr(ObvStr.Sub(t^, 0, pos)); b.Char("*"); b.AddStr(ObvStr.Sub(t^, pos, ObvStr.Len(t^) - pos));
			lines.Set(line - 1, b.Done())
		END;
		b := ObvStr.NewBuilder();
		FOR i := 0 TO lines.len - 1 DO IF i > 0 THEN b.Char(0AX) END; b.AddStr(lines.Get(i)) END;
		RETURN b.Done()
	END ExportEverything;

	(* --- OBNC ------------------------------------------------------------- *)

	PROCEDURE Shell (IN script: ARRAY OF CHAR; timeoutMs: INTEGER; OUT out: Str): INTEGER;
	(* /bin/sh -c script; stdout до маркера; результат — код выхода (128 + n — сигнал), -1 — срок *)
		VAR p: ObvProc.Process; buf: ObvBuf.Buffer; b: Builder; r, i, j: INTEGER; t: Str;
	BEGIN
		p := ObvProc.New("/bin/sh"); p.AddArg("-c");
		b := ObvStr.NewBuilder(); b.Add("( "); b.Add(script); b.Add(" ) </dev/null; rc=$?; echo; echo '#'$rc; echo " + sentinel);
		p.AddArg(b.Done()^);
		out := New("");
		IF ~p.Start() THEN RETURN -2 END;
		p.CloseInput;
		buf := ObvBuf.New();
		r := p.ReadUntil(sentinel, timeoutMs, buf);
		IF r # ObvProc.ok THEN p.Kill; RETURN -1 END;
		p.Close(2000);
		t := ObvStr.Decode(buf, FALSE);
		i := RFind(t^, "#"); IF i < 0 THEN RETURN -2 END;
		j := i; WHILE (j > 0) & (t[j - 1] # 0AX) DO DEC(j) END;
		out := ObvStr.Sub(t^, 0, j);
		RETURN SHORT(Num(t^, i + 1, 10))
	END Shell;

	PROCEDURE FormalStub (b: Builder);
	(* Formal для драйверов OBNC: те же имена и типы, что examples/formal/Formal.obn; при check = FALSE не вызывается *)
		PROCEDURE L (IN s: ARRAY OF CHAR);
		BEGIN
			b.Add(s); b.Char(0AX)
		END L;
	BEGIN
		L("MODULE Formal;"); L("CONST check* = FALSE;");
		L("PROCEDURE Requires*(c: BOOLEAN); END Requires;"); L("PROCEDURE Ensures*(c: BOOLEAN); END Ensures;");
		L("PROCEDURE Modifies*(what: ARRAY OF CHAR); END Modifies;"); L("PROCEDURE NoCallback*; END NoCallback;");
		L("PROCEDURE Invariant*(c: BOOLEAN); END Invariant;"); L("PROCEDURE Decreases*(v: INTEGER); END Decreases;");
		L("PROCEDURE Implies*(a, b: BOOLEAN): BOOLEAN; RETURN ~a OR b END Implies;");
		L("PROCEDURE AnyInt*(): INTEGER; RETURN 0 END AnyInt;"); L("PROCEDURE ResultInt*(): INTEGER; RETURN 0 END ResultInt;");
		L("PROCEDURE ResultBool*(): BOOLEAN; RETURN FALSE END ResultBool;");
		L("PROCEDURE OldChar*(x: CHAR): CHAR; RETURN x END OldChar;");
		L("PROCEDURE IteInt*(c: BOOLEAN; a, b: INTEGER): INTEGER; BEGIN IF c THEN b := a END RETURN b END IteInt;");
		L("PROCEDURE IteBool*(c, a, b: BOOLEAN): BOOLEAN; RETURN c & a OR ~c & b END IteBool;");
		L("PROCEDURE AllInt*(VAR x: INTEGER; c: BOOLEAN): BOOLEAN; RETURN c END AllInt;");
		L("PROCEDURE ExistsInt*(VAR x: INTEGER; c: BOOLEAN): BOOLEAN; RETURN c END ExistsInt;");
		L("PROCEDURE Perm*(a, b: ARRAY OF INTEGER; lo, hi: INTEGER): BOOLEAN; RETURN TRUE END Perm;");	(* COUNT/PERM (TASK.md 10.11) *)
		L("PROCEDURE Count*(a: ARRAY OF INTEGER; v, lo, hi: INTEGER): INTEGER; RETURN 0 END Count;");
		L("PROCEDURE OldInt*(x: INTEGER): INTEGER; RETURN x END OldInt;"); L("PROCEDURE OldBool*(x: BOOLEAN): BOOLEAN; RETURN x END OldBool;");
		L("PROCEDURE Pure*; END Pure;"); L("PROCEDURE Lemma*; END Lemma;"); L("PROCEDURE Contract*; END Contract;");
		L("PROCEDURE Lean*(tactics: ARRAY OF CHAR); END Lean;"); L("PROCEDURE Linear*(type: ARRAY OF CHAR); END Linear;");
		L("PROCEDURE Owner*(type, field: ARRAY OF CHAR); END Owner;");
		L("PROCEDURE Range*(type: ARRAY OF CHAR; lo, hi: INTEGER); END Range;");
		L("PROCEDURE InRange*(type: ARRAY OF CHAR; v: INTEGER); END InRange;");
		L("PROCEDURE ModuleInv*(cond: BOOLEAN); END ModuleInv;");
		L("PROCEDURE ModuleInvTrusted*(cond: BOOLEAN; reason: ARRAY OF CHAR); END ModuleInvTrusted;");
		L("PROCEDURE DefaultModifies*(what: ARRAY OF CHAR); END DefaultModifies;");
		L("END Formal.")
	END FormalStub;

	PROCEDURE NewConfirmer (module, src: Str): Confirmer;
		VAR c: Confirmer; out: Str; rc, i: INTEGER; text, path: Str; bytes: ObvBuf.Buffer; b: Builder;
	BEGIN
		NEW(c); c.module := module; c.counter := 0; c.ok := FALSE;
		rc := Shell("mktemp -d " + "${TMPDIR:-/tmp}/oberon-safety-XXXXXX", 10000, out);
		IF rc # 0 THEN RETURN c END;
		i := 0; WHILE (out[i] # 0X) & (out[i] # 0AX) DO INC(i) END;
		c.dir := ObvStr.Sub(out^, 0, i);
		text := ExportEverything(src);
		b := ObvStr.NewBuilder(); b.AddStr(text); bytes := ObvBuf.New(); b.Encode(bytes);
		path := C.Cat3(c.dir^, "/", C.Cat(module^, ".obn")^);
		c.ok := ObvJsonIo.WriteFile(path^, bytes.data^, bytes.len);
		IF c.ok & (module^ # "Formal") THEN	(* модуль с контрактами Formal (TASK.md 15): заглушка Formal.obn рядом, check = FALSE *)
			b := ObvStr.NewBuilder(); FormalStub(b); bytes := ObvBuf.New(); b.Encode(bytes);
			c.ok := ObvJsonIo.WriteFile(C.Cat(c.dir^, "/Formal.obn")^, bytes.data^, bytes.len)
		END;
		RETURN c
	END NewConfirmer;

	PROCEDURE (c: Confirmer) Close, NEW;
		VAR out: Str; rc: INTEGER;
	BEGIN
		IF c.dir # NIL THEN rc := Shell(C.Cat("rm -rf ", c.dir^)^, 10000, out) END
	END Close;

	PROCEDURE ReadText (IN path: ARRAY OF CHAR): Str;
		VAR buf: ObvBuf.Buffer;
	BEGIN
		buf := ObvBuf.New();
		IF ~ObvJsonIo.ReadFile(path, buf) THEN RETURN New("") END;
		RETURN ObvStr.Decode(buf, FALSE)
	END ReadText;

	PROCEDURE Strip (t: Str): Str;
		VAR i, j: INTEGER;
	BEGIN
		i := 0; WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		j := ObvStr.Len(t^); WHILE (j > i) & ObvStr.IsSpace(t[j - 1]) DO DEC(j) END;
		RETURN ObvStr.Sub(t^, i, j - i)
	END Strip;

	PROCEDURE FirstLine (t: Str): Str;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (t[i] # 0X) & (t[i] # 0AX) DO INC(i) END;
		RETURN ObvStr.Sub(t^, 0, i)
	END FirstLine;

	PROCEDURE (c: Confirmer) Confirm (types: ObvMap.Map; rep: V.Report; cex: Cex; line: INTEGER; kind: Str;
		OUT status, detail: Str), NEW;
		VAR drv, src, err, out, text, first: Str; b: Builder; bytes: ObvBuf.Buffer; rc, i, w: INTEGER; trap: ARRAY 64 OF CHAR;
			sig: ARRAY 64 OF CHAR;
	BEGIN
		IF ~c.ok THEN status := New(driverFailed); detail := New("cannot create the driver directory"); RETURN END;
		INC(c.counter); b := ObvStr.NewBuilder(); b.Add("SafetyDrv"); b.Int(c.counter); drv := b.Done();
		IF drv^ = c.module^ THEN INC(c.counter); b := ObvStr.NewBuilder(); b.Add("SafetyDrv"); b.Int(c.counter); drv := b.Done() END;
		GenerateDriver(c.module, types, rep, cex, drv^, src, err);
		IF err # NIL THEN status := New(driverFailed); detail := C.Cat("cannot generate driver: ", err^); RETURN END;
		b := ObvStr.NewBuilder(); b.AddStr(src); bytes := ObvBuf.New(); b.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(C.Cat3(c.dir^, "/", C.Cat(drv^, ".obn")^)^, bytes.data^, bytes.len) THEN
			status := New(driverFailed); detail := New("cannot write the driver"); RETURN
		END;
		b := ObvStr.NewBuilder();
		b.Add("cd '"); b.AddStr(c.dir); b.Add("' || exit 99; CF=${CFLAGS:-}; LF=${LDFLAGS:-}; ");
		b.Add('if [ -f "$HOME/.local/include/gc.h" ]; then CF="$CF -I$HOME/.local/include"; ');
		b.Add('LF="$LF -L$HOME/.local/lib -Wl,-rpath,$HOME/.local/lib"; fi; ');
		b.Add('O=""; if [ -n "${OBNC:-}" ] && [ -e "$OBNC" ]; then O="$OBNC"; fi; ');
		b.Add('[ -n "$O" ] || O="$(command -v obnc 2>/dev/null)"; ');
		b.Add('[ -n "$O" ] || { [ -e "$HOME/.local/bin/obnc" ] && O="$HOME/.local/bin/obnc"; }; ');
		b.Add('[ -n "$O" ] || exit 127; ');
		b.Add('CFLAGS="$CF -ftrapv" LDFLAGS="$LF" "$O" '); b.AddStr(drv); b.Add(".obn >"); b.AddStr(drv); b.Add(".build 2>&1");
		rc := Shell(b.Done()^, 300000, out);
		IF rc = 127 THEN status := New(driverFailed); detail := New("OBNC not found (set OBNC=path/to/obnc)"); RETURN END;
		IF rc # 0 THEN
			text := Strip(ReadText(C.Cat3(c.dir^, "/", C.Cat(drv^, ".build")^)^));
			status := New(driverFailed); detail := C.Cat("build failed: ", FirstLine(text)^); RETURN
		END;
		b := ObvStr.NewBuilder(); b.Add("cd '"); b.AddStr(c.dir); b.Add("' || exit 99; timeout 10 sh -c 'exec ./"); b.AddStr(drv);
		b.Add(" >"); b.AddStr(drv); b.Add(".run 2>&1' 2>/dev/null");
		rc := Shell(b.Done()^, 30000, out);
		text := Strip(ReadText(C.Cat3(c.dir^, "/", C.Cat(drv^, ".run")^)^));
		IF (rc = 124) OR (rc = -1) THEN status := New(notReproduced); detail := New("no trap; driver timed out after 10s"); RETURN END;
		IF rc = 0 THEN status := New(notReproduced); detail := New("driver ran cleanly (exit 0)"); RETURN END;
		IF rc > 128 THEN
			CASE rc - 128 OF
			| 6: sig := "abort (-ftrapv overflow trap or C assert)"
			| 8: sig := "SIGFPE (division trap)"
			| 11: sig := "SIGSEGV (crash)"
			| 4: sig := "SIGILL"
			| 5: sig := "SIGTRAP"
			| 7: sig := "SIGBUS"
			| 9: sig := "SIGKILL"
			ELSE b := ObvStr.NewBuilder(); b.Add("signal "); b.Int(rc - 128); sig := b.Done()$
			END;
			status := New(confirmed);
			IF text^ # "" THEN detail := C.Cat3(sig, ": ", FirstLine(text)^) ELSE detail := New(sig) END;
			RETURN
		END;
		IF text^ # "" THEN first := FirstLine(text) ELSE b := ObvStr.NewBuilder(); b.Add("exit status "); b.Int(rc); first := b.Done() END;
		(* OBNC: «(Module.obn:LINE)» *)
		i := Find(first^, C.Cat3("(", c.module^, ".obn:")^);
		IF (line > 0) & (i >= 0) THEN
			w := SHORT(Num(first^, i + ObvStr.Len(c.module^) + 6, 10));
			IF w # line THEN
				TrapText(kind^, trap);
				IF ~((trap # "") & (Find(first^, trap) >= 0) & (w = line + 1)) THEN
					status := New(notReproduced); detail := C.Cat("driver trapped elsewhere: ", first^); RETURN
				END
			END
		END;
		status := New(confirmed); detail := first
	END Confirm;

	(* --- находки ------------------------------------------------------------ *)

	PROCEDURE CollectFindings* (reps: A.List): A.List;
	(** collect_findings: одна находка на проверку (строка, колонка, вид, метка) и процедуру *)
		VAR out, group: A.List; i, j, k, n: INTEGER; rep: V.Report; o, r, rep0: V.Obligation; keys: Names; groups: ObvMap.Map;
			key: Str; b: Builder; x: ANYPTR; f, g: Finding; failed, unknown: BOOLEAN;
	BEGIN
		out := A.NewList();
		FOR i := 0 TO reps.len - 1 DO
			rep := reps.Get(i)(V.Report); keys := A.NewNames(); groups := ObvMap.New();
			FOR j := 0 TO rep.obligations.len - 1 DO
				o := rep.obligations.Get(j)(V.Obligation);
				b := ObvStr.NewBuilder(); b.Int(o.line); b.Char(1X); b.Int(o.col); b.Char(1X); b.AddStr(o.kind); b.Char(1X); b.AddStr(o.label);
				key := b.Done(); x := groups.Get(key^);
				IF x = NIL THEN group := A.NewList(); groups.Put(key^, group); keys.Add(key) ELSE group := x(A.List) END;
				group.Add(o)
			END;
			FOR j := 0 TO keys.len - 1 DO
				group := groups.Get(keys.Get(j)^)(A.List);
				rep0 := NIL; failed := FALSE; unknown := FALSE;
				FOR k := 0 TO group.len - 1 DO
					r := group.Get(k)(V.Obligation);
					IF (r.status = S.failed) & ~failed THEN failed := TRUE; rep0 := r END
				END;
				IF ~failed THEN
					FOR k := 0 TO group.len - 1 DO
						r := group.Get(k)(V.Obligation);
						IF r.status = S.unknown THEN
							IF ~unknown OR r.candidate & ~rep0.candidate THEN rep0 := r END;
							unknown := TRUE
						END
					END
				END;
				IF rep0 = NIL THEN rep0 := group.Get(0)(V.Obligation) END;
				NEW(f); f.rep := rep; f.kind := rep0.kind; f.label := rep0.label; f.line := rep0.line; f.col := rep0.col;
				IF failed THEN f.status := S.failed ELSIF unknown THEN f.status := S.unknown ELSE f.status := S.proved END;
				f.ob := rep0; f.reason := rep0.reason; f.candidate := rep0.candidate;
				out.Add(f)
			END
		END;
		(* устойчивая сортировка по (строка процедуры, строка, колонка) *)
		n := out.len;
		FOR i := 1 TO n - 1 DO
			f := out.Get(i)(Finding); k := i;
			LOOP
				IF k = 0 THEN EXIT END;
				g := out.Get(k - 1)(Finding);
				IF (g.rep.proc.line > f.rep.proc.line) OR (g.rep.proc.line = f.rep.proc.line) & ((g.line > f.line) OR (g.line = f.line) & (g.col > f.col)) THEN
					out.Set(k, g); DEC(k)
				ELSE EXIT
				END
			END;
			out.Set(k, f)
		END;
		RETURN out
	END CollectFindings;

	PROCEDURE Analyse* (findings: A.List; m: Sm.ModuleInfo; solver: S.Solver; src: Str; confirm: BOOLEAN);
	(** analyse_findings: контрпримеры и подтверждение OBNC *)
		VAR i: INTEGER; f: Finding; c: Confirmer; line: INTEGER;
	BEGIN
		c := NIL;
		IF confirm & (src # NIL) THEN c := NewConfirmer(m.name, src) END;
		solver.timeoutMs := 10000;
		FOR i := 0 TO findings.len - 1 DO
			f := findings.Get(i)(Finding);
			IF ((f.status = S.failed) OR (f.status = S.unknown) & f.candidate) & ~V.PastDeadline() & ~V.ModQueryOver(110) THEN	(* --deadline / --module-query-budget: без входов *)
				V.Trace("cex", f.label^); f.cex := ConcreteCex(solver, f.rep, f.ob);
				IF (c # NIL) & (f.kind^ # "module_invariant") & (f.kind^ # "proc_refinement") THEN
					IF f.cex = NIL THEN f.confStatus := New(driverFailed); f.confDetail := New("no concrete counterexample")
					ELSE
						IF f.ob.originLine > 0 THEN line := f.ob.originLine ELSE line := f.line END;
						c.Confirm(m.types, f.rep, f.cex, line, f.kind, f.confStatus, f.confDetail)
					END
				END
			END
		END;
		IF c # NIL THEN c.Close END
	END Analyse;

	PROCEDURE Report* (findings: A.List; m: Sm.ModuleInfo; IN filename: ARRAY OF CHAR; showProved: BOOLEAN; out: Builder;
		OUT proved, failed, unknown: INTEGER);
	(** print_safety_report *)
		VAR i, k: INTEGER; f: Finding; name, cur, text: Str; st: ARRAY 8 OF CHAR;
	BEGIN
		out.Add("Safety check of "); out.Add(filename); out.Add(" ("); out.AddStr(m.name); out.Add("): parameters unconstrained");
		out.Char(0AX);
		proved := 0; failed := 0; unknown := 0; cur := NIL;
		FOR i := 0 TO findings.len - 1 DO
			f := findings.Get(i)(Finding);
			IF f.status = S.proved THEN INC(proved) ELSIF f.status = S.failed THEN INC(failed) ELSE INC(unknown) END;
			IF ~((f.status = S.proved) & (~showProved OR (f.kind^ = "loop_entry") OR (f.kind^ = "loop_preservation"))) THEN
				IF f.rep.moduleBody THEN name := New("module body") ELSE name := f.rep.name END;
				IF (cur = NIL) OR (cur^ # name^) THEN out.Add("  "); out.AddStr(name); out.Char(0AX); cur := name END;
				IF f.status = S.proved THEN st := "PASS   " ELSIF f.status = S.failed THEN st := "FAIL   " ELSE st := "UNKNOWN" END;
				text := KindText(f.kind^, f.label);
				IF (f.ob.originLine > 0) & (Find(f.label^, " in ") >= 0) THEN
					k := RFind(f.label^, " in ");
					text := C.Cat(text^, ObvStr.Sub(f.label^, k, ObvStr.Len(f.label^) - k)^)
				END;
				out.Add("    "); out.Add(st); out.Char(" "); out.Add(filename); out.Char(":"); out.Int(f.line); out.Char(":"); out.Int(f.col);
				out.Add("  "); out.AddStr(text); out.Char(0AX);
				IF (f.status = S.unknown) & (f.reason # NIL) & (f.reason^ # "") THEN
					out.Add("       reason: "); out.AddStr(f.reason); out.Char(0AX)
				END;
				IF f.cex # NIL THEN
					IF f.cex.exact THEN out.Add("       input: ") ELSE out.Add("       candidate input: ") END;
					FormatInputs(f.cex, out); out.Char(0AX)
				ELSIF f.status = S.failed THEN out.Add("       input: (could not extract concrete values)"); out.Char(0AX)
				END;
				IF f.confStatus # NIL THEN out.Add("       "); out.AddStr(f.confStatus); out.Add(": "); out.AddStr(f.confDetail); out.Char(0AX) END
			END
		END;
		out.Add("  "); out.Int(findings.len); out.Add(" check(s): "); out.Int(proved); out.Add(" proved, "); out.Int(failed);
		out.Add(" failed, "); out.Int(unknown); out.Add(" unknown"); out.Char(0AX); out.Char(0AX)
	END Report;

END ObvSafety.
