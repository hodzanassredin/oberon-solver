MODULE ObvProofJson;
(** JSON формул, определений и доказательных термов (fol.py: expr_to_dict/expr_from_dict,
	definition_*; proof_json.py: proof_to_dict/proof_from_dict), M7. Порядок ключей —
	как в словарях Python. Ошибки разбора — как исключения Python (KeyError "'value'",
	ValueError "unknown formula node kind 'x'", AttributeError "'str' object has no
	attribute 'get'", ...), через состояние ObvFol. str()/repr() значений JSON — PyStr/PyRepr. *)

	IMPORT ObvStr, J := ObvJson, F := ObvFol, P := ObvProof, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Builder = ObvStr.Builder;

	(* --- str() и repr() значений json.loads ------------------------------ *)

	PROCEDURE^ Repr (v: J.Value; s: Builder);

	PROCEDURE Repr (v: J.Value; s: Builder);
		VAR i: INTEGER; o: J.Obj;
	BEGIN
		IF v = NIL THEN s.Add("None"); RETURN END;
		WITH v: J.Null DO s.Add("None")
		| v: J.Bool DO IF v.b THEN s.Add("True") ELSE s.Add("False") END
		| v: J.Num DO s.AddStr(v.text)
		| v: J.String DO s.Repr(v.s^)
		| v: J.Arr DO
			s.Char("[");
			FOR i := 0 TO v.Len() - 1 DO IF i > 0 THEN s.Add(", ") END; Repr(v.Item(i), s) END;
			s.Char("]")
		| v: J.Obj DO
			o := v; s.Char("{");
			FOR i := 0 TO o.Len() - 1 DO IF i > 0 THEN s.Add(", ") END; s.Repr(o.Key(i)^); s.Add(": "); Repr(o.Val(i), s) END;
			s.Char("}")
		END
	END Repr;

	PROCEDURE PyRepr* (v: J.Value): Str;
	(** repr(x) значения json.loads *)
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); Repr(v, s); RETURN s.Done()
	END PyRepr;

	PROCEDURE PyStr* (v: J.Value): Str;
	(** str(x) значения json.loads *)
	BEGIN
		IF (v # NIL) & (v IS J.String) THEN RETURN v(J.String).s END;
		RETURN PyRepr(v)
	END PyStr;

	PROCEDURE TypeName (v: J.Value): Str;
	BEGIN
		RETURN J.TypeName(v)
	END TypeName;

	PROCEDURE NoGet (v: J.Value);
	(* data.get(...) у не-словаря *)
	BEGIN
		F.Raise(F.attributeError, F.Cat("'", TypeName(v)^, "' object has no attribute 'get'", ""))
	END NoGet;

	PROCEDURE Item* (v: J.Value; IN key: ARRAY OF CHAR): J.Value;
	(** data[key]: KeyError/TypeError как в Python; NIL при ошибке *)
		VAR r: J.Value; t: Str;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		IF (v # NIL) & (v IS J.Obj) THEN
			r := v(J.Obj).Get(key);
			IF r = NIL THEN F.Raise(F.keyError, F.Msg("", key, "")) END;
			RETURN r
		END;
		t := TypeName(v);
		IF t^ = "str" THEN F.RaiseS(F.typeError, "string indices must be integers, not 'str'")
		ELSIF t^ = "list" THEN F.RaiseS(F.typeError, "list indices must be integers or slices, not str")
		ELSE F.Raise(F.typeError, F.Cat("'", t^, "' object is not subscriptable", ""))
		END;
		RETURN NIL
	END Item;

	PROCEDURE StrItem (v: J.Value; IN key: ARRAY OF CHAR): Str;
	(* str(data[key]) *)
		VAR x: J.Value;
	BEGIN
		x := Item(v, key); IF x = NIL THEN RETURN NIL END;
		RETURN PyStr(x)
	END StrItem;

	PROCEDURE Iter (v: J.Value): A.List;
	(* iter(x) для полей-списков: элементы J.Value (строка — символы, словарь — ключи) *)
		VAR l: A.List; i: INTEGER; s: Str; b: Builder;
	BEGIN
		l := A.NewList();
		IF v IS J.Arr THEN FOR i := 0 TO v(J.Arr).Len() - 1 DO l.Add(v(J.Arr).Item(i)) END
		ELSIF v IS J.Obj THEN FOR i := 0 TO v(J.Obj).Len() - 1 DO l.Add(J.NewStr(v(J.Obj).Key(i))) END
		ELSIF v IS J.String THEN
			s := v(J.String).s; i := 0;
			WHILE s[i] # 0X DO b := ObvStr.NewBuilder(); b.Char(s[i]); l.Add(J.NewStr(b.Done())); INC(i) END
		ELSE F.Raise(F.typeError, F.Cat("'", TypeName(v)^, "' object is not iterable", "")); RETURN NIL
		END;
		RETURN l
	END Iter;

	PROCEDURE GetList (o: J.Obj; IN key: ARRAY OF CHAR): A.List;
	(* data.get(key, []) как итерируемое *)
		VAR v: J.Value;
	BEGIN
		v := o.Get(key);
		IF v = NIL THEN RETURN A.NewList() END;
		RETURN Iter(v)
	END GetList;

	PROCEDURE PyInt (v: J.Value; OUT x: LONGINT): BOOLEAN;
	(* int(x) *)
		VAR s: Str; i: INTEGER; neg: BOOLEAN; b: Builder;
	BEGIN
		x := 0;
		WITH v: J.Num DO
			IF v.isInt THEN x := v.int; RETURN TRUE END;
			s := v.text; i := 0; neg := s[0] = "-"; IF neg THEN i := 1 END;
			WHILE (s[i] >= "0") & (s[i] <= "9") DO x := x * 10 + ORD(s[i]) - ORD("0"); INC(i) END;
			IF neg THEN x := -x END;
			RETURN TRUE
		| v: J.Bool DO IF v.b THEN x := 1 END; RETURN TRUE
		| v: J.String DO
			s := v.s; i := 0;
			WHILE ObvStr.IsSpace(s[i]) DO INC(i) END;
			neg := FALSE; IF (s[i] = "-") OR (s[i] = "+") THEN neg := s[i] = "-"; INC(i) END;
			IF (s[i] >= "0") & (s[i] <= "9") THEN
				WHILE (s[i] >= "0") & (s[i] <= "9") OR (s[i] = "_") & (s[i + 1] >= "0") & (s[i + 1] <= "9") DO
					IF s[i] # "_" THEN x := x * 10 + ORD(s[i]) - ORD("0") END; INC(i)
				END;
				WHILE ObvStr.IsSpace(s[i]) DO INC(i) END;
				IF s[i] = 0X THEN IF neg THEN x := -x END; RETURN TRUE END
			END;
			b := ObvStr.NewBuilder(); b.Add("invalid literal for int() with base 10: "); b.Repr(s^);
			F.Raise(F.valueError, b.Done()); RETURN FALSE
		ELSE
			F.Raise(F.typeError, F.Cat("int() argument must be a string, a bytes-like object or a real number, not '",
				TypeName(v)^, "'", "")); RETURN FALSE
		END
	END PyInt;

	PROCEDURE Truthy (v: J.Value): BOOLEAN;
	(* bool(x) *)
	BEGIN
		WITH v: J.Null DO RETURN FALSE
		| v: J.Bool DO RETURN v.b
		| v: J.Num DO RETURN ~((v.text^ = "0") OR (v.text^ = "0.0") OR (v.text^ = "-0.0"))
		| v: J.String DO RETURN v.s^ # ""
		| v: J.Arr DO RETURN v.Len() > 0
		| v: J.Obj DO RETURN v.Len() > 0
		END
	END Truthy;

	(* --- формулы ---------------------------------------------------------- *)

	PROCEDURE ExprToJson* (e: F.Expr): J.Obj;
	(** expr_to_dict *)
		VAR o, var: J.Obj; a: J.Arr; i: INTEGER;
	BEGIN
		o := J.NewObj();
		WITH e: F.IntConst DO o.Put("node", J.NewString("int")); o.Put("value", J.NewInt(e.value))
		| e: F.BoolConst DO o.Put("node", J.NewString("bool")); o.Put("value", J.NewBool(e.value))
		| e: F.Var DO o.Put("node", J.NewString("var")); o.Put("name", J.NewStr(e.name)); o.Put("sort", J.NewStr(e.sort))
		| e: F.App DO
			o.Put("node", J.NewString("app")); o.Put("name", J.NewStr(e.name)); o.Put("sort", J.NewStr(e.sort));
			a := J.NewArr(); FOR i := 0 TO F.N(e.args) - 1 DO a.Add(ExprToJson(e.args[i])) END;
			o.Put("args", a)
		| e: F.Quant DO
			o.Put("node", J.NewString("quant")); o.Put("kind", J.NewStr(e.kind));
			var := J.NewObj(); var.Put("name", J.NewStr(e.var.name)); var.Put("sort", J.NewStr(e.var.sort));
			o.Put("var", var); o.Put("body", ExprToJson(e.body))
		END;
		RETURN o
	END ExprToJson;

	PROCEDURE ExprFromJson* (v: J.Value): F.Expr;
	(** expr_from_dict; NIL при ошибке *)
		VAR o: J.Obj; node, x: J.Value; n, name, sort, kind: Str; xi: LONGINT; l, args: A.List; i: INTEGER;
			e: F.Expr; var: F.Var; s: Builder;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		o := J.AsObj(v);
		IF o = NIL THEN NoGet(v); RETURN NIL END;
		node := o.Get("node");
		IF (node # NIL) & (node IS J.String) THEN n := node(J.String).s ELSE n := ObvStr.New("") END;
		IF (node # NIL) & (node IS J.String) & (n^ = "int") THEN
			x := Item(o, "value"); IF x = NIL THEN RETURN NIL END;
			IF ~PyInt(x, xi) THEN RETURN NIL END;
			RETURN F.NewInt(xi)
		ELSIF (node # NIL) & (node IS J.String) & (n^ = "bool") THEN
			x := Item(o, "value"); IF x = NIL THEN RETURN NIL END;
			RETURN F.NewBool(Truthy(x))
		ELSIF (node # NIL) & (node IS J.String) & (n^ = "var") THEN
			name := StrItem(o, "name"); IF name = NIL THEN RETURN NIL END;
			sort := StrItem(o, "sort"); IF sort = NIL THEN RETURN NIL END;
			RETURN F.NewVar(name, sort)
		ELSIF (node # NIL) & (node IS J.String) & (n^ = "app") THEN
			name := StrItem(o, "name"); IF name = NIL THEN RETURN NIL END;
			l := GetList(o, "args"); IF l = NIL THEN RETURN NIL END;
			args := A.NewList();
			FOR i := 0 TO l.len - 1 DO
				e := ExprFromJson(l.Get(i)(J.Value)); IF e = NIL THEN RETURN NIL END;
				args.Add(e)
			END;
			sort := StrItem(o, "sort"); IF sort = NIL THEN RETURN NIL END;
			RETURN F.NewApp(name, F.ArgsOf(args), sort)
		ELSIF (node # NIL) & (node IS J.String) & (n^ = "quant") THEN
			x := Item(o, "var"); IF x = NIL THEN RETURN NIL END;
			name := StrItem(x, "name"); IF name = NIL THEN RETURN NIL END;
			sort := StrItem(x, "sort"); IF sort = NIL THEN RETURN NIL END;
			var := F.NewVar(name, sort);
			kind := StrItem(o, "kind"); IF kind = NIL THEN RETURN NIL END;
			x := Item(o, "body"); IF x = NIL THEN RETURN NIL END;
			e := ExprFromJson(x); IF e = NIL THEN RETURN NIL END;
			RETURN F.NewQuant(kind, var, e)
		END;
		s := ObvStr.NewBuilder(); s.Add("unknown formula node kind "); s.AddStr(PyRepr(node));
		F.Raise(F.valueError, s.Done()); RETURN NIL
	END ExprFromJson;

	PROCEDURE DefToJson* (d: F.Definition): J.Obj;
	(** definition_to_dict *)
		VAR o, p: J.Obj; a: J.Arr; i: INTEGER;
	BEGIN
		o := J.NewObj(); o.Put("name", J.NewStr(d.name));
		a := J.NewArr();
		FOR i := 0 TO F.NV(d.params) - 1 DO
			p := J.NewObj(); p.Put("name", J.NewStr(d.params[i].name)); p.Put("sort", J.NewStr(d.params[i].sort)); a.Add(p)
		END;
		o.Put("params", a); o.Put("ret_sort", J.NewStr(d.retSort)); o.Put("body", ExprToJson(d.body));
		RETURN o
	END DefToJson;

	PROCEDURE DefFromJson* (v: J.Value): F.Definition;
	(** definition_from_dict *)
		VAR o: J.Obj; l: A.List; params: F.Vars; i: INTEGER; name, sort, ret: Str; x: J.Value; body: F.Expr;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		o := J.AsObj(v);
		IF o = NIL THEN NoGet(v); RETURN NIL END;
		l := GetList(o, "params"); IF l = NIL THEN RETURN NIL END;
		IF l.len > 0 THEN NEW(params, l.len) ELSE params := NIL END;
		FOR i := 0 TO l.len - 1 DO
			name := StrItem(l.Get(i)(J.Value), "name"); IF name = NIL THEN RETURN NIL END;
			sort := StrItem(l.Get(i)(J.Value), "sort"); IF sort = NIL THEN RETURN NIL END;
			params[i] := F.NewVar(name, sort)
		END;
		name := StrItem(o, "name"); IF name = NIL THEN RETURN NIL END;
		ret := StrItem(o, "ret_sort"); IF ret = NIL THEN RETURN NIL END;
		x := Item(o, "body"); IF x = NIL THEN RETURN NIL END;
		body := ExprFromJson(x); IF body = NIL THEN RETURN NIL END;
		RETURN F.NewDefinition(name, params, ret, body)
	END DefFromJson;

	(* --- доказательства --------------------------------------------------- *)

	PROCEDURE NamesJson (n: A.Names): J.Arr;
		VAR a: J.Arr; i: INTEGER;
	BEGIN
		a := J.NewArr(); FOR i := 0 TO n.len - 1 DO a.Add(J.NewStr(n.Get(i))) END;
		RETURN a
	END NamesJson;

	PROCEDURE TermsJson (t: F.Exprs): J.Arr;
		VAR a: J.Arr; i: INTEGER;
	BEGIN
		a := J.NewArr(); FOR i := 0 TO F.N(t) - 1 DO a.Add(ExprToJson(t[i])) END;
		RETURN a
	END TermsJson;

	PROCEDURE UsingJson (n: A.Names): J.Value;
	BEGIN
		IF n = NIL THEN RETURN J.NewNull() END;
		RETURN NamesJson(n)
	END UsingJson;

	PROCEDURE ProofToJson* (p: P.Term): J.Obj;
	(** proof_to_dict *)
		VAR o: J.Obj;
	BEGIN
		o := J.NewObj();
		WITH p: P.Smt DO o.Put("node", J.NewString("smt")); o.Put("using", UsingJson(p.using))
		| p: P.SmtClaim DO
			o.Put("node", J.NewString("smt_claim")); o.Put("formula", ExprToJson(p.formula)); o.Put("using", UsingJson(p.using))
		| p: P.Hyp DO o.Put("node", J.NewString("use_hyp")); o.Put("name", J.NewStr(p.name))
		| p: P.OracleLemma DO
			o.Put("node", J.NewString("oracle_lemma")); o.Put("name", J.NewStr(p.name));
			o.Put("terms", TermsJson(p.terms)); o.Put("hypotheses", NamesJson(p.hyps))
		| p: P.ForallIntro DO
			o.Put("node", J.NewString("forall_intro")); o.Put("name", J.NewStr(p.name)); o.Put("body", ProofToJson(p.body))
		| p: P.ImpliesIntro DO
			o.Put("node", J.NewString("implies_intro")); o.Put("name", J.NewStr(p.name)); o.Put("body", ProofToJson(p.body))
		| p: P.Have DO
			o.Put("node", J.NewString("have")); o.Put("name", J.NewStr(p.name));
			o.Put("formula_proof", ProofToJson(p.fp)); o.Put("body", ProofToJson(p.body))
		| p: P.Induction DO
			o.Put("node", J.NewString("induction")); o.Put("fresh", J.NewStr(p.fresh)); o.Put("ih_name", J.NewStr(p.ihName));
			o.Put("base", ProofToJson(p.base)); o.Put("step", ProofToJson(p.step))
		| p: P.OracleClaim DO
			o.Put("node", J.NewString("oracle_claim")); o.Put("name", J.NewStr(p.name));
			o.Put("terms", TermsJson(p.terms)); o.Put("hypotheses", NamesJson(p.hyps))
		| p: P.ForallElim DO o.Put("node", J.NewString("forall_elim")); o.Put("hyp", J.NewStr(p.hyp)); o.Put("term", ExprToJson(p.term))
		| p: P.HypRef DO o.Put("node", J.NewString("hyp")); o.Put("name", J.NewStr(p.name))
		END;
		RETURN o
	END ProofToJson;

	PROCEDURE UsingFrom (o: J.Obj): A.Names;
	(* tuple(using) if using is not None else None; элементы — str() *)
		VAR v: J.Value; l: A.List; n: A.Names; i: INTEGER;
	BEGIN
		v := o.Get("using");
		IF (v = NIL) OR (v IS J.Null) THEN RETURN NIL END;
		l := Iter(v); IF l = NIL THEN RETURN NIL END;
		n := A.NewNames(); FOR i := 0 TO l.len - 1 DO n.Add(PyStr(l.Get(i)(J.Value))) END;
		RETURN n
	END UsingFrom;

	PROCEDURE TermsFrom (o: J.Obj): F.Exprs;
		VAR l, r: A.List; i: INTEGER; e: F.Expr;
	BEGIN
		l := GetList(o, "terms"); IF l = NIL THEN RETURN NIL END;
		r := A.NewList();
		FOR i := 0 TO l.len - 1 DO e := ExprFromJson(l.Get(i)(J.Value)); IF e = NIL THEN RETURN NIL END; r.Add(e) END;
		RETURN F.ArgsOf(r)
	END TermsFrom;

	PROCEDURE HypsFrom (o: J.Obj): A.Names;
		VAR l: A.List; n: A.Names; i: INTEGER;
	BEGIN
		l := GetList(o, "hypotheses"); IF l = NIL THEN RETURN NIL END;
		n := A.NewNames(); FOR i := 0 TO l.len - 1 DO n.Add(PyStr(l.Get(i)(J.Value))) END;
		RETURN n
	END HypsFrom;

	PROCEDURE ProofFromJson* (v: J.Value): P.Term;
	(** proof_from_dict; NIL при ошибке *)
		VAR o: J.Obj; node, x: J.Value; n, name, name2: Str; using, hyps: A.Names; e: F.Expr; t: F.Exprs;
			a, b: P.Term; s: Builder;
	BEGIN
		IF ~F.Ok() THEN RETURN NIL END;
		o := J.AsObj(v);
		IF o = NIL THEN NoGet(v); RETURN NIL END;
		node := o.Get("node");
		IF (node # NIL) & (node IS J.String) THEN n := node(J.String).s ELSE n := ObvStr.New("") END;
		IF ~((node # NIL) & (node IS J.String)) THEN
		ELSIF n^ = "smt" THEN
			using := UsingFrom(o); IF ~F.Ok() THEN RETURN NIL END;
			RETURN P.NewSmt(using)
		ELSIF n^ = "smt_claim" THEN
			x := Item(o, "formula"); IF x = NIL THEN RETURN NIL END;
			e := ExprFromJson(x); IF e = NIL THEN RETURN NIL END;
			using := UsingFrom(o); IF ~F.Ok() THEN RETURN NIL END;
			RETURN P.NewSmtClaim(e, using)
		ELSIF n^ = "use_hyp" THEN
			name := StrItem(o, "name"); IF name = NIL THEN RETURN NIL END;
			RETURN P.NewHyp(name)
		ELSIF (n^ = "oracle_lemma") OR (n^ = "oracle_claim") THEN
			name := StrItem(o, "name"); IF name = NIL THEN RETURN NIL END;
			t := TermsFrom(o); IF t = NIL THEN RETURN NIL END;
			hyps := HypsFrom(o); IF hyps = NIL THEN RETURN NIL END;
			IF n^ = "oracle_lemma" THEN RETURN P.NewOracleLemma(name, t, hyps) END;
			RETURN P.NewOracleClaim(name, t, hyps)
		ELSIF (n^ = "forall_intro") OR (n^ = "implies_intro") THEN
			name := StrItem(o, "name"); IF name = NIL THEN RETURN NIL END;
			x := Item(o, "body"); IF x = NIL THEN RETURN NIL END;
			a := ProofFromJson(x); IF a = NIL THEN RETURN NIL END;
			IF n^ = "forall_intro" THEN RETURN P.NewForallIntro(name, a) END;
			RETURN P.NewImpliesIntro(name, a)
		ELSIF n^ = "have" THEN
			name := StrItem(o, "name"); IF name = NIL THEN RETURN NIL END;
			x := Item(o, "formula_proof"); IF x = NIL THEN RETURN NIL END;
			a := ProofFromJson(x); IF a = NIL THEN RETURN NIL END;
			x := Item(o, "body"); IF x = NIL THEN RETURN NIL END;
			b := ProofFromJson(x); IF b = NIL THEN RETURN NIL END;
			RETURN P.NewHave(name, a, b)
		ELSIF n^ = "induction" THEN
			name := StrItem(o, "fresh"); IF name = NIL THEN RETURN NIL END;
			name2 := StrItem(o, "ih_name"); IF name2 = NIL THEN RETURN NIL END;
			x := Item(o, "base"); IF x = NIL THEN RETURN NIL END;
			a := ProofFromJson(x); IF a = NIL THEN RETURN NIL END;
			x := Item(o, "step"); IF x = NIL THEN RETURN NIL END;
			b := ProofFromJson(x); IF b = NIL THEN RETURN NIL END;
			RETURN P.NewInduction(name, name2, a, b)
		ELSIF n^ = "forall_elim" THEN
			name := StrItem(o, "hyp"); IF name = NIL THEN RETURN NIL END;
			x := Item(o, "term"); IF x = NIL THEN RETURN NIL END;
			e := ExprFromJson(x); IF e = NIL THEN RETURN NIL END;
			RETURN P.NewForallElim(name, e)
		ELSIF n^ = "hyp" THEN
			name := StrItem(o, "name"); IF name = NIL THEN RETURN NIL END;
			RETURN P.NewHypRef(name)
		END;
		s := ObvStr.NewBuilder(); s.Add("unknown proof node "); s.AddStr(PyRepr(node));
		F.Raise(F.valueError, s.Done()); RETURN NIL
	END ProofFromJson;

END ObvProofJson.
