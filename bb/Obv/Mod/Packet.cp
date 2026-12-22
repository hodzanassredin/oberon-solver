MODULE ObvPacket;
(** Пакет передачи цели агенту и ядру (proof_engine.HandoffPacket, M7): цель,
	формальные определения, переменные, предположения, леммы и аксиомы;
	проверка, JSON (to_dict/from_dict), ключ packet_key (sha256 канонического
	JSON), замкнутость (is_closed_packet) и классификатор classify_packet. *)

	IMPORT ObvStr, ObvMap, ObvBuf, J := ObvJson, F := ObvFol, PJ := ObvProofJson, ObvSha256, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;

		Packet* = POINTER TO RECORD
			goal*: F.Expr;
			defs*: A.List;	(** of F.Definition *)
			variables*: Map;	(** имя -> сорт (F.Box) *)
			assumptions*, lemmas*, axioms*: Map;	(** имя -> F.Expr *)
			constraints*, metadata*: J.Obj;
			version*: LONGINT
		END;

		Classification* = POINTER TO RECORD
			method-, reason-: Str	(** "smt" | "agent" *)
		END;

	PROCEDURE New* (goal: F.Expr): Packet;
		VAR p: Packet;
	BEGIN
		NEW(p); p.goal := goal; p.defs := A.NewList(); p.variables := ObvMap.New();
		p.assumptions := ObvMap.New(); p.lemmas := ObvMap.New(); p.axioms := ObvMap.New();
		p.constraints := J.NewObj(); p.metadata := J.NewObj(); p.version := 1;
		RETURN p
	END New;

	PROCEDURE (p: Packet) Copy* (): Packet, NEW;
	(** dataclasses.replace(p) *)
		VAR r: Packet;
	BEGIN
		NEW(r); r^ := p^; RETURN r
	END Copy;

	PROCEDURE AddGroup (group: Map; IN kind: ARRAY OF CHAR; out: Map): BOOLEAN;
		VAR j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; s: ObvStr.Builder;
	BEGIN
		FOR j := 0 TO group.Slots() - 1 DO
			IF group.At(j, k, v, x) THEN
				IF out.Has(k^) THEN
					s := ObvStr.NewBuilder(); s.Add("duplicate "); s.Add(kind); s.Add(" name "); s.Repr(k^);
					s.Add("; assumption/lemma/axiom names share one namespace"); F.Raise(F.valueError, s.Done()); RETURN FALSE
				END;
				out.Put(k^, v)
			END
		END;
		RETURN TRUE
	END AddGroup;

	PROCEDURE (p: Packet) AllNamedFormulas* (): Map, NEW;
	(** all_named_formulas; NIL — повтор имени (ValueError) *)
		VAR m: Map;
	BEGIN
		m := ObvMap.New();
		IF ~AddGroup(p.assumptions, "assumption", m) OR ~AddGroup(p.lemmas, "lemma", m) OR ~AddGroup(p.axioms, "axiom", m) THEN
			RETURN NIL
		END;
		RETURN m
	END AllNamedFormulas;

	PROCEDURE (p: Packet) Validate* (): Map, NEW;
	(** validate: определения (имя -> Definition); NIL при ошибке *)
		VAR j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; s: ObvStr.Builder; defs, formulas: Map; e: F.Expr;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		FOR j := 0 TO p.variables.Slots() - 1 DO
			IF p.variables.At(j, k, v, x) THEN
				IF k^ = "" THEN F.RaiseS(F.valueError, "empty variable name"); RETURN NIL END;
				IF ~F.IsSort(v(F.Box).s) THEN
					s := ObvStr.NewBuilder(); s.Add("variable "); s.Repr(k^); s.Add(" has unsupported sort "); s.Repr(v(F.Box).s^);
					F.Raise(F.valueError, s.Done()); RETURN NIL
				END
			END
		END;
		defs := F.ValidateDefinitions(p.defs); IF defs = NIL THEN RETURN NIL END;
		formulas := p.AllNamedFormulas(); IF formulas = NIL THEN RETURN NIL END;
		FOR j := 0 TO formulas.Slots() - 1 DO
			IF formulas.At(j, k, v, x) THEN
				e := F.Unfold(v(F.Expr), defs); IF e = NIL THEN RETURN NIL END;
				IF ~F.TypecheckFormula(e, p.variables, NIL) THEN RETURN NIL END
			END
		END;
		e := F.Unfold(p.goal, defs); IF e = NIL THEN RETURN NIL END;
		IF ~F.TypecheckFormula(e, p.variables, NIL) THEN RETURN NIL END;
		RETURN defs
	END Validate;

	(* --- JSON -------------------------------------------------------------- *)

	PROCEDURE FormulasJson (m: Map): J.Obj;
		VAR o: J.Obj; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		o := J.NewObj();
		FOR j := 0 TO m.Slots() - 1 DO IF m.At(j, k, v, x) THEN o.Put(k^, PJ.ExprToJson(v(F.Expr))) END END;
		RETURN o
	END FormulasJson;

	PROCEDURE VariablesJson (m: Map): J.Obj;
		VAR o: J.Obj; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		o := J.NewObj();
		FOR j := 0 TO m.Slots() - 1 DO IF m.At(j, k, v, x) THEN o.Put(k^, J.NewStr(v(F.Box).s)) END END;
		RETURN o
	END VariablesJson;

	PROCEDURE DefsJson (l: A.List): J.Arr;
		VAR a: J.Arr; i: INTEGER;
	BEGIN
		a := J.NewArr(); FOR i := 0 TO l.len - 1 DO a.Add(PJ.DefToJson(l.Get(i)(F.Definition))) END;
		RETURN a
	END DefsJson;

	PROCEDURE (p: Packet) ToJson* (): J.Obj, NEW;
	(** to_dict *)
		VAR o: J.Obj;
	BEGIN
		o := J.NewObj();
		o.Put("version", J.NewInt(p.version)); o.Put("metadata", p.metadata); o.Put("variables", VariablesJson(p.variables));
		o.Put("definitions", DefsJson(p.defs)); o.Put("assumptions", FormulasJson(p.assumptions));
		o.Put("lemmas", FormulasJson(p.lemmas)); o.Put("axioms", FormulasJson(p.axioms));
		o.Put("goal", PJ.ExprToJson(p.goal)); o.Put("constraints", p.constraints);
		RETURN o
	END ToJson;

	PROCEDURE GetDict (o: J.Obj; IN key: ARRAY OF CHAR): J.Obj;
	(* data.get(key, {}) как словарь; не словарь — ValueError (dict(x) не определён) *)
		VAR v: J.Value;
	BEGIN
		v := o.Get(key);
		IF v = NIL THEN RETURN J.NewObj() END;
		IF v IS J.Obj THEN RETURN v(J.Obj) END;
		IF (v IS J.Arr) & (v(J.Arr).Len() = 0) THEN RETURN J.NewObj() END;
		F.Raise(F.typeError, F.Cat("'", J.TypeName(v)^, "' object is not a mapping", "")); RETURN NIL
	END GetDict;

	PROCEDURE FormulasFrom (o: J.Obj; IN key: ARRAY OF CHAR): Map;
		VAR d: J.Obj; m: Map; i: INTEGER; e: F.Expr;
	BEGIN
		d := GetDict(o, key); IF d = NIL THEN RETURN NIL END;
		m := ObvMap.New();
		FOR i := 0 TO d.Len() - 1 DO
			e := PJ.ExprFromJson(d.Val(i)); IF e = NIL THEN RETURN NIL END;
			m.Put(d.Key(i)^, e)
		END;
		RETURN m
	END FormulasFrom;

	PROCEDURE FromJson* (v: J.Value): Packet;
	(** HandoffPacket.from_dict; NIL при ошибке *)
		VAR o, d: J.Obj; p: Packet; g: F.Expr; x: J.Value; arr: J.Arr; i: INTEGER; def: F.Definition; n: J.Num;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		o := J.AsObj(v);
		IF o = NIL THEN F.Raise(F.typeError, F.Cat(J.TypeName(v)^, " indices must be integers", "", "")); RETURN NIL END;
		x := PJ.Item(o, "goal"); IF x = NIL THEN RETURN NIL END;
		g := PJ.ExprFromJson(x); IF g = NIL THEN RETURN NIL END;
		p := New(g);
		x := o.Get("definitions");
		IF x # NIL THEN
			arr := J.AsArr(x);
			IF arr = NIL THEN F.Raise(F.typeError, F.Cat("'", J.TypeName(x)^, "' object is not iterable", "")); RETURN NIL END;
			FOR i := 0 TO arr.Len() - 1 DO
				def := PJ.DefFromJson(arr.Item(i)); IF def = NIL THEN RETURN NIL END;
				p.defs.Add(def)
			END
		END;
		d := GetDict(o, "variables"); IF d = NIL THEN RETURN NIL END;
		FOR i := 0 TO d.Len() - 1 DO F.PutS(p.variables, d.Key(i)^, PJ.PyStr(d.Val(i))) END;
		p.assumptions := FormulasFrom(o, "assumptions"); IF p.assumptions = NIL THEN RETURN NIL END;
		p.lemmas := FormulasFrom(o, "lemmas"); IF p.lemmas = NIL THEN RETURN NIL END;
		p.axioms := FormulasFrom(o, "axioms"); IF p.axioms = NIL THEN RETURN NIL END;
		d := GetDict(o, "constraints"); IF d = NIL THEN RETURN NIL END; p.constraints := d.Copy();
		d := GetDict(o, "metadata"); IF d = NIL THEN RETURN NIL END; p.metadata := d.Copy();
		x := o.Get("version");
		IF x # NIL THEN
			IF (x IS J.Num) & x(J.Num).isInt THEN p.version := x(J.Num).int
			ELSIF x IS J.Bool THEN IF x(J.Bool).b THEN p.version := 1 ELSE p.version := 0 END
			ELSE F.Raise(F.valueError, F.Cat("invalid literal for int() with base 10: ", PJ.PyRepr(x)^, "", "")); RETURN NIL
			END
		END;
		RETURN p
	END FromJson;

	PROCEDURE (p: Packet) Key* (): Str, NEW;
	(** packet_key *)
		VAR o: J.Obj; b: ObvBuf.Buffer;
	BEGIN
		o := J.NewObj();
		o.Put("variables", VariablesJson(p.variables)); o.Put("definitions", DefsJson(p.defs));
		o.Put("assumptions", FormulasJson(p.assumptions)); o.Put("lemmas", FormulasJson(p.lemmas));
		o.Put("axioms", FormulasJson(p.axioms)); o.Put("goal", PJ.ExprToJson(p.goal));
		b := ObvBuf.New(); J.DumpsBytes(o, J.compact, TRUE, b);
		RETURN ObvSha256.HexDigest(b)
	END Key;

	PROCEDURE (p: Packet) IsClosed* (): BOOLEAN, NEW;
	(** is_closed_packet; ошибка определений — в состоянии ObvFol *)
		VAR defs, fv: Map; e: F.Expr;
	BEGIN
		IF (p.assumptions.Count() > 0) OR (p.lemmas.Count() > 0) OR (p.axioms.Count() > 0) THEN RETURN FALSE END;
		defs := F.ValidateDefinitions(p.defs); IF defs = NIL THEN RETURN FALSE END;
		e := F.Unfold(p.goal, defs); IF e = NIL THEN RETURN FALSE END;
		fv := F.FreeVars(e); IF fv = NIL THEN RETURN FALSE END;
		RETURN fv.Count() = 0
	END IsClosed;

	PROCEDURE Classify* (p: Packet): Classification;
	(** classify_packet; NIL при ошибке определений *)
		VAR defs: Map; l: A.List; c: Classification; i, j: INTEGER; e: F.Expr; k: ObvMap.Key; v: ANYPTR; x: LONGINT; g: Map;
	BEGIN
		defs := F.ValidateDefinitions(p.defs); IF defs = NIL THEN RETURN NIL END;
		l := A.NewList(); l.Add(p.goal);
		FOR i := 0 TO 2 DO
			IF i = 0 THEN g := p.assumptions ELSIF i = 1 THEN g := p.lemmas ELSE g := p.axioms END;
			FOR j := 0 TO g.Slots() - 1 DO IF g.At(j, k, v, x) THEN l.Add(v) END END
		END;
		NEW(c);
		FOR i := 0 TO l.len - 1 DO
			e := F.Unfold(l.Get(i)(F.Expr), defs); IF e = NIL THEN RETURN NIL END;
			IF F.ContainsQuantifier(e) THEN
				c.method := ObvStr.New("agent");
				c.reason := ObvStr.New("the goal or an assumption contains quantifiers after unfolding definitions");
				RETURN c
			END
		END;
		c.method := ObvStr.New("smt"); c.reason := ObvStr.New("no quantifiers remain after unfolding definitions");
		RETURN c
	END Classify;

END ObvPacket.
