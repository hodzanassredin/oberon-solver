MODULE ObvSmtFol;
(** Мост от термов SMT-LIB верификатора к FOL доказательств (smt_fol.py и
	_packet_for_obligation_result из verifier.py, M7). Поддержан только фрагмент,
	который порождает ObvVc: Int, Bool, массивы Int, арифметика, сравнения,
	связки, select/store, forall/exists. Битовые векторы, ite, массивы Bool и
	неизвестные функции отвергаются — тогда обязательство решает z3 напрямую.
	Именованные вызовы помощников (Named) заменяют точный встроенный терм
	вызовом AllLess(a, lo, key); для аргументов-массивов добавляются ограничения
	len(a) = длина. *)

	IMPORT ObvStr, ObvMap, X := ObvSexp, F := ObvFol, Pk := ObvPacket, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;
		Builder = ObvStr.Builder;

		Named* = POINTER TO RECORD	(** NamedSpecCall *)
			name-, retSort-: Str;
			args-, lengths-: A.Names	(** тексты термов; lengths[i] = "" — не массив (None) *)
		END;

		Decls* = POINTER TO ABSTRACT RECORD END;	(** builder.declarations: имя -> текст сорта *)

	PROCEDURE (d: Decls) Sort* (IN name: ARRAY OF CHAR): Str, NEW, ABSTRACT;

	PROCEDURE NewNamed* (name, retSort: Str; args, lengths: A.Names): Named;
		VAR n: Named;
	BEGIN
		NEW(n); n.name := name; n.retSort := retSort; n.args := args; n.lengths := lengths; RETURN n
	END NewNamed;

	PROCEDURE SameNames (a, b: A.Names): BOOLEAN;
		VAR i: INTEGER; x, y: Str;
	BEGIN
		IF a.len # b.len THEN RETURN FALSE END;
		FOR i := 0 TO a.len - 1 DO
			x := a.Get(i); y := b.Get(i);
			IF (x = NIL) # (y = NIL) THEN RETURN FALSE END;
			IF (x # NIL) & (x^ # y^) THEN RETURN FALSE END
		END;
		RETURN TRUE
	END SameNames;

	PROCEDURE (n: Named) Equal* (m: Named): BOOLEAN, NEW;
	(** равенство dataclass *)
	BEGIN
		RETURN (n.name^ = m.name^) & (n.retSort^ = m.retSort^) & SameNames(n.args, m.args) & SameNames(n.lengths, m.lengths)
	END Equal;

	PROCEDURE Fail (msg: Str);
	BEGIN
		F.Raise(F.conversionError, msg)
	END Fail;

	PROCEDURE Repr (n: X.Node; s: Builder);
	(* repr() узла Python: строка или список *)
		VAR i: INTEGER;
	BEGIN
		IF n.atom # NIL THEN s.Repr(n.atom^)
		ELSE
			s.Char("[");
			FOR i := 0 TO n.Len() - 1 DO IF i > 0 THEN s.Add(", ") END; Repr(n.Kid(i), s) END;
			s.Char("]")
		END
	END Repr;

	PROCEDURE ParseOne (IN text: ARRAY OF CHAR): X.Node;
		VAR l: A.List; s: Builder;
	BEGIN
		l := X.Parse(text);
		IF l.len # 1 THEN
			s := ObvStr.NewBuilder(); s.Add("expected one SMT term, got "); s.Int(l.len); s.Add(" in "); s.Repr(text);
			Fail(s.Done()); RETURN NIL
		END;
		RETURN l.Get(0)(X.Node)
	END ParseOne;

	PROCEDURE Canonical* (IN text: ARRAY OF CHAR): Str;
	(** canonical_smt_term; NIL — не один терм (ошибка в состоянии ObvFol) *)
		VAR n: X.Node;
	BEGIN
		n := ParseOne(text); IF n = NIL THEN RETURN NIL END;
		RETURN X.ToStr(n)
	END Canonical;

	PROCEDURE SortFromSmt (n: X.Node): Str;
		VAR t: Str; s: Builder;
	BEGIN
		t := X.ToStr(n);
		IF n.atom # NIL THEN
			IF t^ = "Int" THEN RETURN F.intS ELSIF t^ = "Bool" THEN RETURN F.boolS END
		ELSIF t^ = "(Array Int Int)" THEN
			(* в Python список не хешируется: TypeError; здесь — та же ветка отказа *)
			RETURN F.arrS
		END;
		s := ObvStr.NewBuilder(); s.Add("unsupported SMT sort "); Repr(n, s); Fail(s.Done()); RETURN NIL
	END SortFromSmt;

	PROCEDURE SortText (IN t: ARRAY OF CHAR): Str;
		VAR s: Builder;
	BEGIN
		IF t = "Int" THEN RETURN F.intS ELSIF t = "Bool" THEN RETURN F.boolS ELSIF t = "(Array Int Int)" THEN RETURN F.arrS END;
		s := ObvStr.NewBuilder(); s.Add("unsupported SMT sort "); s.Repr(t); Fail(s.Done()); RETURN NIL
	END SortText;

	PROCEDURE IsIntLit (IN a: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; IF a[0] = "-" THEN i := 1 END;
		IF a[i] = 0X THEN RETURN FALSE END;
		WHILE a[i] # 0X DO IF (a[i] < "0") OR (a[i] > "9") THEN RETURN FALSE END; INC(i) END;
		RETURN TRUE
	END IsIntLit;

	PROCEDURE IntOf (IN a: ARRAY OF CHAR): LONGINT;
		VAR i: INTEGER; x: LONGINT; neg: BOOLEAN;
	BEGIN
		i := 0; neg := a[0] = "-"; IF neg THEN i := 1 END; x := 0;
		WHILE a[i] # 0X DO x := x * 10 + ORD(a[i]) - ORD("0"); INC(i) END;
		IF neg THEN x := -x END;
		RETURN x
	END IntOf;

	PROCEDURE Atom (a: Str; bound: Map; decls: Decls): F.Expr;
		VAR srt: Str; s: Builder;
	BEGIN
		IF a^ = "true" THEN RETURN F.NewBool(TRUE) END;
		IF a^ = "false" THEN RETURN F.NewBool(FALSE) END;
		IF IsIntLit(a^) THEN RETURN F.NewInt(IntOf(a^)) END;
		srt := F.GetS(bound, a^); IF srt # NIL THEN RETURN F.NewVar(a, srt) END;
		srt := decls.Sort(a^);
		IF srt # NIL THEN srt := SortText(srt^); IF srt = NIL THEN RETURN NIL END; RETURN F.NewVar(a, srt) END;
		s := ObvStr.NewBuilder(); s.Add("undeclared SMT symbol "); s.Repr(a^); Fail(s.Done()); RETURN NIL
	END Atom;

	PROCEDURE Convert (n: X.Node; bound: Map; decls: Decls; named: Map; constraints: A.List): F.Expr;
		VAR key, op, nm, srt: Str; v: ANYPTR; nc: Named; args, names, sorts: A.List; i: INTEGER; x, lv, body: F.Expr;
			s: Builder; bound2: Map; b: X.Node; isForall: BOOLEAN;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		IF n.atom # NIL THEN RETURN Atom(n.atom, bound, decls) END;
		IF n.Len() = 0 THEN s := ObvStr.NewBuilder(); s.Add("invalid SMT term node "); Repr(n, s); Fail(s.Done()); RETURN NIL END;
		key := X.ToStr(n);
		IF named # NIL THEN v := named.Get(key^) ELSE v := NIL END;
		IF v # NIL THEN
			nc := v(Named); args := A.NewList();
			FOR i := 0 TO nc.args.len - 1 DO
				b := ParseOne(nc.args.Get(i)^); IF b = NIL THEN RETURN NIL END;
				x := Convert(b, bound, decls, named, constraints); IF x = NIL THEN RETURN NIL END;
				args.Add(x)
			END;
			IF args.len # nc.lengths.len THEN
				s := ObvStr.NewBuilder(); s.Add("named call "); s.Repr(nc.name^); s.Add(" has mismatched argument metadata");
				Fail(s.Done()); RETURN NIL
			END;
			IF constraints # NIL THEN
				FOR i := 0 TO args.len - 1 DO
					IF nc.lengths.Get(i)^ # "" THEN
						b := ParseOne(nc.lengths.Get(i)^); IF b = NIL THEN RETURN NIL END;
						lv := Convert(b, bound, decls, named, constraints); IF lv = NIL THEN RETURN NIL END;
						constraints.Add(F.App2("=", F.App1("len", args.Get(i)(F.Expr), F.intS), lv, F.boolS))
					END
				END
			END;
			RETURN F.NewApp(nc.name, F.ArgsOf(args), nc.retSort)
		END;
		IF n.Kid(0).atom = NIL THEN
			s := ObvStr.NewBuilder(); s.Add("unsupported SMT operator "); Repr(n.Kid(0), s); Fail(s.Done()); RETURN NIL
		END;
		op := n.Kid(0).atom;
		IF (op^ = "forall") OR (op^ = "exists") THEN
			IF n.Len() # 3 THEN Fail(F.Cat(op^, " expects binders and a body", "", "")); RETURN NIL END;
			b := n.Kid(1);
			IF (b.atom # NIL) OR (b.Len() = 0) THEN Fail(F.Cat(op^, " expects a non-empty binder list", "", "")); RETURN NIL END;
			bound2 := F.CopyMap(bound); names := A.NewList(); sorts := A.NewList();
			FOR i := 0 TO b.Len() - 1 DO
				IF (b.Kid(i).atom # NIL) OR (b.Kid(i).Len() # 2) THEN
					s := ObvStr.NewBuilder(); s.Add("unsupported "); s.AddStr(op); s.Add(" binder "); Repr(b.Kid(i), s);
					Fail(s.Done()); RETURN NIL
				END;
				IF b.Kid(i).Kid(0).atom = NIL THEN
					s := ObvStr.NewBuilder(); s.Add("invalid bound variable name "); Repr(b.Kid(i).Kid(0), s); Fail(s.Done()); RETURN NIL
				END;
				nm := b.Kid(i).Kid(0).atom;
				IF F.GetS(bound2, nm^) # NIL THEN
					s := ObvStr.NewBuilder(); s.Add("duplicate bound variable "); s.Repr(nm^); Fail(s.Done()); RETURN NIL
				END;
				srt := SortFromSmt(b.Kid(i).Kid(1)); IF srt = NIL THEN RETURN NIL END;
				F.PutS(bound2, nm^, srt); names.Add(F.NewVar(nm, srt))
			END;
			body := Convert(n.Kid(2), bound2, decls, named, constraints); IF body = NIL THEN RETURN NIL END;
			isForall := op^ = "forall";
			FOR i := names.len - 1 TO 0 BY -1 DO
				IF isForall THEN body := F.Forall(names.Get(i)(F.Var), body) ELSE body := F.Exists(names.Get(i)(F.Var), body) END
			END;
			RETURN body
		END;
		args := A.NewList();
		FOR i := 1 TO n.Len() - 1 DO
			x := Convert(n.Kid(i), bound, decls, named, constraints); IF x = NIL THEN RETURN NIL END;
			args.Add(x)
		END;
		IF (op^ = "and") OR (op^ = "or") THEN
			IF args.len = 0 THEN RETURN F.NewBool(op^ = "and") END;
			IF args.len = 1 THEN RETURN args.Get(0)(F.Expr) END;
			RETURN F.NewApp(op, F.ArgsOf(args), F.boolS)
		ELSIF op^ = "not" THEN
			IF args.len # 1 THEN Fail(ObvStr.New("not expects one argument")); RETURN NIL END;
			RETURN F.NewApp(op, F.ArgsOf(args), F.boolS)
		ELSIF (op^ = "=>") OR (op^ = "=") OR (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN
			IF args.len # 2 THEN Fail(F.Cat(op^, " expects two arguments", "", "")); RETURN NIL END;
			RETURN F.NewApp(op, F.ArgsOf(args), F.boolS)
		ELSIF (op^ = "+") OR (op^ = "*") THEN
			IF args.len < 2 THEN Fail(F.Cat(op^, " expects at least two arguments", "", "")); RETURN NIL END;
			RETURN F.NewApp(op, F.ArgsOf(args), F.intS)
		ELSIF op^ = "-" THEN
			IF (args.len # 1) & (args.len # 2) THEN Fail(ObvStr.New("- expects one or two arguments")); RETURN NIL END;
			RETURN F.NewApp(op, F.ArgsOf(args), F.intS)
		ELSIF (op^ = "div") OR (op^ = "mod") OR (op^ = "select") THEN
			IF args.len # 2 THEN Fail(F.Cat(op^, " expects two arguments", "", "")); RETURN NIL END;
			RETURN F.NewApp(op, F.ArgsOf(args), F.intS)
		ELSIF op^ = "store" THEN
			IF args.len # 3 THEN Fail(ObvStr.New("store expects three arguments")); RETURN NIL END;
			RETURN F.NewApp(op, F.ArgsOf(args), F.arrS)
		END;
		s := ObvStr.NewBuilder(); s.Add("unsupported SMT operator "); s.Repr(op^); Fail(s.Done()); RETURN NIL
	END Convert;

	PROCEDURE ToFol* (IN text: ARRAY OF CHAR; decls: Decls; named: Map; constraints: A.List): F.Expr;
	(** smt_term_to_fol; NIL — FolConversionError в состоянии ObvFol *)
		VAR n: X.Node;
	BEGIN
		n := ParseOne(text); IF n = NIL THEN RETURN NIL END;
		RETURN Convert(n, ObvMap.New(), decls, named, constraints)
	END ToFol;

	PROCEDURE Conjuncts (e: F.Expr; out: A.List);
		VAR i: INTEGER;
	BEGIN
		IF F.IsApp(e, "and", -1) THEN
			IF F.N(e(F.App).args) = 0 THEN out.Add(F.NewBool(TRUE)) END;
			FOR i := 0 TO F.N(e(F.App).args) - 1 DO Conjuncts(e(F.App).args[i], out) END
		ELSE out.Add(e)
		END
	END Conjuncts;

	PROCEDURE Prefixed (IN prefix: ARRAY OF CHAR; err: Str): Str;
	BEGIN
		RETURN F.Cat(prefix, err^, "", "")
	END Prefixed;

	PROCEDURE PacketFor* (asm: A.Names; goal: Str; decls: Decls; named: Map; defs: A.List; OUT bridgeError: Str): Pk.Packet;
	(** _packet_for_obligation_result: NIL и текст ошибки моста — пакет не построен *)
		VAR assumptions, existing, variables, fv: Map; constraints, converted, cs: A.List; counter, i, j: INTEGER;
			f, g, c: F.Expr; s: Builder; name, key: Str; p: Pk.Packet; k: ObvMap.Key; v: ANYPTR; x: LONGINT; srt: Str;
	BEGIN
		bridgeError := NIL; F.Clear;
		IF (named # NIL) & (named.Count() = 0) THEN named := NIL END;
		assumptions := ObvMap.New(); constraints := A.NewList(); converted := A.NewList(); counter := 0;
		FOR i := 0 TO asm.len - 1 DO
			IF asm.Get(i)^ # "true" THEN
				f := ToFol(asm.Get(i)^, decls, named, constraints);
				IF f = NIL THEN bridgeError := Prefixed("FOL bridge rejected the obligation: ", F.errMsg); F.Clear; RETURN NIL END;
				cs := A.NewList(); Conjuncts(f, cs);
				FOR j := 0 TO cs.len - 1 DO
					INC(counter); s := ObvStr.NewBuilder(); s.Add("h_"); s.Int(counter);
					assumptions.Put(s.Done()^, cs.Get(j)); converted.Add(cs.Get(j))
				END
			END
		END;
		g := ToFol(goal^, decls, named, constraints);
		IF g = NIL THEN bridgeError := Prefixed("FOL bridge rejected the obligation: ", F.errMsg); F.Clear; RETURN NIL END;
		converted.Add(g);
		existing := ObvMap.New();
		FOR j := 0 TO assumptions.Slots() - 1 DO
			IF assumptions.At(j, k, v, x) THEN existing.Put(F.FormulaKey(v(F.Expr))^, NIL) END
		END;
		FOR i := 0 TO constraints.len - 1 DO
			c := constraints.Get(i)(F.Expr); key := F.FormulaKey(c);
			IF ~existing.Has(key^) THEN
				existing.Put(key^, NIL);
				INC(counter); s := ObvStr.NewBuilder(); s.Add("len_constraint_"); s.Int(counter); name := s.Done();
				WHILE assumptions.Has(name^) DO
					INC(counter); s := ObvStr.NewBuilder(); s.Add("len_constraint_"); s.Int(counter); name := s.Done()
				END;
				assumptions.Put(name^, c); converted.Add(c)
			END
		END;
		variables := ObvMap.New();
		FOR i := 0 TO converted.len - 1 DO
			fv := F.FreeVars(converted.Get(i)(F.Expr));
			IF fv = NIL THEN bridgeError := Prefixed("FOL bridge could not collect variables: ", F.errMsg); F.Clear; RETURN NIL END;
			FOR j := 0 TO fv.Slots() - 1 DO
				IF fv.At(j, k, v, x) THEN
					srt := F.GetS(variables, k^);
					IF (srt # NIL) & (srt^ # v(F.Box).s^) THEN
						s := ObvStr.NewBuilder(); s.Add("FOL bridge could not collect variables: conflicting sorts for "); s.Repr(k^);
						bridgeError := s.Done(); RETURN NIL
					END;
					F.PutS(variables, k^, v(F.Box).s)
				END
			END
		END;
		p := Pk.New(g); p.defs := defs; p.variables := variables; p.assumptions := assumptions;
		IF p.Validate() = NIL THEN bridgeError := Prefixed("FOL packet validation failed: ", F.errMsg); F.Clear; RETURN NIL END;
		RETURN p
	END PacketFor;

END ObvSmtFol.
