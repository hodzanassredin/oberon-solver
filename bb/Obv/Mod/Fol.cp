MODULE ObvFol;
(** Формулы первого порядка доказательной подсистемы (fol.py, M7): целые,
	булевы, массивы (Array Int Int), кванторы, арифметика, равенство и
	именованные определения; свободные переменные, подстановка без захвата,
	проверка сортов, развёртка определений, SMT-LIB, человекочитаемая запись
	и канонический ключ formula_key (json.dumps(sort_keys=True, separators=(",", ":"))).
	Часть доверенного ядра (TCB.md): модуль не зависит от SMT и z3.

	Исключения Python заменены состоянием ошибки модуля: Raise запоминает
	первую ошибку (вид и текст str(exc)), функции возвращают NIL/FALSE,
	вызывающий проверяет Ok(). Виды повторяют классы исключений, которые
	различает Python (ValueError, KernelError, OracleError, ...). *)

	IMPORT ObvStr, ObvMap, A := ObvAst;

	CONST
		valueError* = 1; kernelError* = 2; oracleError* = 3; keyError* = 4; typeError* = 5;
		runtimeError* = 6; attributeError* = 7; conversionError* = 8; timeoutError* = 9;

	TYPE
		Str* = ObvStr.Str;
		Builder = ObvStr.Builder;
		Map* = ObvMap.Map;

		Expr* = POINTER TO ABSTRACT RECORD sort-: Str END;
		Exprs* = POINTER TO ARRAY OF Expr;
		IntConst* = POINTER TO RECORD (Expr) value-: LONGINT END;
		BoolConst* = POINTER TO RECORD (Expr) value-: BOOLEAN END;
		Var* = POINTER TO RECORD (Expr) name-: Str END;
		App* = POINTER TO RECORD (Expr) name-: Str; args-: Exprs END;
		Quant* = POINTER TO RECORD (Expr) kind-: Str; var-: Var; body-: Expr END;
		Vars* = POINTER TO ARRAY OF Var;

		Definition* = POINTER TO RECORD
			name-: Str;
			params-: Vars;
			retSort-: Str;
			body-: Expr
		END;

		Box* = POINTER TO RECORD s-: Str END;	(** строка в ObvMap (значение ANYPTR) *)

		Bound = POINTER TO RECORD name, sort: Str; next: Bound END;	(* переменные кванторов, ближняя первой *)

	VAR
		intS-, boolS-, arrS-: Str;	(** INT, BOOL, ARRAY_INT *)
		errKind-: INTEGER;	(** 0 — ошибки нет *)
		errMsg-: Str;

	(* --- ошибки ---------------------------------------------------------- *)

	PROCEDURE Raise* (kind: INTEGER; msg: Str);
	(** raise: первая ошибка остаётся *)
	BEGIN
		ASSERT(kind > 0, 20); ASSERT(msg # NIL, 21);
		IF errKind = 0 THEN errKind := kind; errMsg := msg END
	END Raise;

	PROCEDURE RaiseS* (kind: INTEGER; IN msg: ARRAY OF CHAR);
	BEGIN
		Raise(kind, ObvStr.New(msg))
	END RaiseS;

	PROCEDURE Ok* (): BOOLEAN;
	BEGIN
		RETURN errKind = 0
	END Ok;

	PROCEDURE Clear*;
	(** except: ошибка обработана *)
	BEGIN
		errKind := 0; errMsg := NIL
	END Clear;

	PROCEDURE Msg* (IN a: ARRAY OF CHAR; IN name: ARRAY OF CHAR; IN b: ARRAY OF CHAR): Str;
	(** a + repr(name) + b *)
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add(a); s.Repr(name); s.Add(b);
		RETURN s.Done()
	END Msg;

	PROCEDURE Cat* (IN a, b, c, d: ARRAY OF CHAR): Str;
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add(a); s.Add(b); s.Add(c); s.Add(d);
		RETURN s.Done()
	END Cat;

	PROCEDURE PutS* (m: Map; IN key: ARRAY OF CHAR; s: Str);
	(** m[key] = s (строка) *)
		VAR b: Box;
	BEGIN
		NEW(b); b.s := s; m.Put(key, b)
	END PutS;

	PROCEDURE GetS* (m: Map; IN key: ARRAY OF CHAR): Str;
	(** m.get(key) для строковых значений; NIL — нет *)
		VAR v: ANYPTR;
	BEGIN
		v := m.Get(key);
		IF v = NIL THEN RETURN NIL END;
		RETURN v(Box).s
	END GetS;

	PROCEDURE IsSort* (s: Str): BOOLEAN;
	(** s in SORTS *)
	BEGIN
		RETURN (s # NIL) & ((s^ = "Int") OR (s^ = "Bool") OR (s^ = "ArrayIntInt"))
	END IsSort;

	PROCEDURE SmtSort* (sort: Str): Str;
	BEGIN
		IF sort^ = "Int" THEN RETURN ObvStr.New("Int")
		ELSIF sort^ = "Bool" THEN RETURN ObvStr.New("Bool")
		ELSIF sort^ = "ArrayIntInt" THEN RETURN ObvStr.New("(Array Int Int)")
		END;
		Raise(valueError, Msg("unknown sort ", sort^, "")); RETURN NIL
	END SmtSort;

	(* --- конструкторы ---------------------------------------------------- *)

	PROCEDURE NewInt* (x: LONGINT): IntConst;
		VAR e: IntConst;
	BEGIN
		NEW(e); e.value := x; e.sort := intS; RETURN e
	END NewInt;

	PROCEDURE NewBool* (x: BOOLEAN): BoolConst;
		VAR e: BoolConst;
	BEGIN
		NEW(e); e.value := x; e.sort := boolS; RETURN e
	END NewBool;

	PROCEDURE NewVar* (name, sort: Str): Var;
		VAR e: Var;
	BEGIN
		ASSERT(name # NIL, 20); ASSERT(sort # NIL, 21);
		NEW(e); e.name := name; e.sort := sort; RETURN e
	END NewVar;

	PROCEDURE NewApp* (name: Str; args: Exprs; sort: Str): App;
		VAR e: App;
	BEGIN
		ASSERT(name # NIL, 20); ASSERT(sort # NIL, 22);
		NEW(e); e.name := name; e.args := args; e.sort := sort; RETURN e
	END NewApp;

	PROCEDURE NewQuant* (kind: Str; var: Var; body: Expr): Quant;
		VAR e: Quant;
	BEGIN
		ASSERT(var # NIL, 20); ASSERT(body # NIL, 21);
		NEW(e); e.kind := kind; e.var := var; e.body := body; e.sort := boolS; RETURN e
	END NewQuant;

	PROCEDURE N* (a: Exprs): INTEGER;
	(** длина кортежа; NIL — пустой (в BlackBox нет массивов длины 0) *)
	BEGIN
		IF a = NIL THEN RETURN 0 END;
		RETURN LEN(a^)
	END N;

	PROCEDURE NV* (a: Vars): INTEGER;
	BEGIN
		IF a = NIL THEN RETURN 0 END;
		RETURN LEN(a^)
	END NV;

	PROCEDURE Args0* (): Exprs;
		VAR a: Exprs; n: INTEGER;
	BEGIN
		a := NIL; RETURN a	(* массивов длины 0 в BlackBox нет: пустой кортеж — NIL *)
	END Args0;

	PROCEDURE Args1* (x: Expr): Exprs;
		VAR a: Exprs;
	BEGIN
		NEW(a, 1); a[0] := x; RETURN a
	END Args1;

	PROCEDURE Args2* (x, y: Expr): Exprs;
		VAR a: Exprs;
	BEGIN
		NEW(a, 2); a[0] := x; a[1] := y; RETURN a
	END Args2;

	PROCEDURE ArgsOf* (l: A.List): Exprs;
	(** tuple(list) *)
		VAR a: Exprs; i: INTEGER;
	BEGIN
		IF l.len = 0 THEN RETURN NIL END;
		NEW(a, l.len); FOR i := 0 TO l.len - 1 DO a[i] := l.Get(i)(Expr) END;
		RETURN a
	END ArgsOf;

	PROCEDURE App1* (IN name: ARRAY OF CHAR; x: Expr; sort: Str): App;
	BEGIN
		RETURN NewApp(ObvStr.New(name), Args1(x), sort)
	END App1;

	PROCEDURE App2* (IN name: ARRAY OF CHAR; x, y: Expr; sort: Str): App;
	BEGIN
		RETURN NewApp(ObvStr.New(name), Args2(x, y), sort)
	END App2;

	PROCEDURE Implies* (a, b: Expr): App;
	BEGIN
		RETURN App2("=>", a, b, boolS)
	END Implies;

	PROCEDURE Forall* (v: Var; body: Expr): Quant;
	BEGIN
		RETURN NewQuant(ObvStr.New("forall"), v, body)
	END Forall;

	PROCEDURE Exists* (v: Var; body: Expr): Quant;
	BEGIN
		RETURN NewQuant(ObvStr.New("exists"), v, body)
	END Exists;

	PROCEDURE NewDefinition* (name: Str; params: Vars; retSort: Str; body: Expr): Definition;
		VAR d: Definition;
	BEGIN
		ASSERT(name # NIL, 20); ASSERT(retSort # NIL, 22); ASSERT(body # NIL, 23);
		NEW(d); d.name := name; d.params := params; d.retSort := retSort; d.body := body;
		RETURN d
	END NewDefinition;

	PROCEDURE IsApp* (e: Expr; IN name: ARRAY OF CHAR; n: INTEGER): BOOLEAN;
	(** isinstance(e, App) and e.name == name and len(e.args) == n (n < 0 — любое) *)
	BEGIN
		RETURN (e # NIL) & (e IS App) & (e(App).name^ = name) & ((n < 0) OR (N(e(App).args) = n))
	END IsApp;

	PROCEDURE IsForall* (e: Expr): BOOLEAN;
	BEGIN
		RETURN (e # NIL) & (e IS Quant) & (e(Quant).kind^ = "forall")
	END IsForall;

	(* --- свободные переменные и подстановка ------------------------------ *)

	PROCEDURE Merge (inner, out: Map): BOOLEAN;
	(* out.update(inner) с проверкой сортов (free_vars для App) *)
		VAR j: INTEGER; k: ObvMap.Key; v, old: ANYPTR; x: LONGINT;
	BEGIN
		FOR j := 0 TO inner.Slots() - 1 DO
			IF inner.At(j, k, v, x) THEN
				old := out.Get(k^);
				IF (old # NIL) & (old(Box).s^ # v(Box).s^) THEN
					Raise(valueError, Msg("variable ", k^, " used with conflicting sorts")); RETURN FALSE
				END;
				out.Put(k^, v)
			END
		END;
		RETURN TRUE
	END Merge;

	PROCEDURE FreeVars* (e: Expr): Map;
	(** free_vars: имя -> сорт (Str) в порядке dict Python; NIL при ошибке *)
		VAR out, inner: Map; i: INTEGER; b: BOOLEAN;
	BEGIN
		IF errKind # 0 THEN RETURN NIL END;
		out := ObvMap.New();
		WITH e: Var DO PutS(out, e.name^, e.sort)
		| e: App DO
			FOR i := 0 TO N(e.args) - 1 DO
				inner := FreeVars(e.args[i]); IF inner = NIL THEN RETURN NIL END;
				IF ~Merge(inner, out) THEN RETURN NIL END
			END
		| e: Quant DO
			out := FreeVars(e.body); IF out = NIL THEN RETURN NIL END;
			b := out.Delete(e.var.name^)
		ELSE
		END;
		RETURN out
	END FreeVars;

	PROCEDURE CopyMap* (m: Map): Map;
	(** dict(m) *)
		VAR r: Map; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		r := ObvMap.New();
		FOR j := 0 TO m.Slots() - 1 DO
			IF m.At(j, k, v, x) THEN r.Put(k^, v); r.PutInt(k^, x) END
		END;
		RETURN r
	END CopyMap;

	PROCEDURE AddKeys* (src, dst: Map);
	(** set.update(keys) *)
		VAR j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		FOR j := 0 TO src.Slots() - 1 DO
			IF src.At(j, k, v, x) & ~dst.Has(k^) THEN dst.Put(k^, NIL) END
		END
	END AddKeys;

	PROCEDURE FreshName* (IN base: ARRAY OF CHAR; used: Map): Str;
	(** _fresh_name: base, base_1, base_2, ...; результат добавляется в used *)
		VAR name: Str; counter: INTEGER; b: Builder;
	BEGIN
		name := ObvStr.New(base); counter := 1;
		WHILE used.Has(name^) DO
			b := ObvStr.NewBuilder(); b.Add(base); b.Char("_"); b.Int(counter); name := b.Done(); INC(counter)
		END;
		used.Put(name^, NIL);
		RETURN name
	END FreshName;

	PROCEDURE Single* (IN name: ARRAY OF CHAR; t: Expr): Map;
	(** {name: t} *)
		VAR m: Map;
	BEGIN
		m := ObvMap.New(); m.Put(name, t); RETURN m
	END Single;

	PROCEDURE Subst* (e: Expr; mapping: Map): Expr;
	(** subst: подстановка без захвата (mapping: имя -> Expr); NIL при ошибке *)
		VAR args: Exprs; i, j: INTEGER; m1, used, fv: Map; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
			capture: BOOLEAN; nv: Var; renamed, body: Expr; name: Str;
	BEGIN
		IF errKind # 0 THEN RETURN NIL END;
		WITH e: Var DO
			v := mapping.Get(e.name^);
			IF v # NIL THEN RETURN v(Expr) END;
			RETURN e
		| e: App DO
			IF N(e.args) > 0 THEN NEW(args, N(e.args)) ELSE args := NIL END;
			FOR i := 0 TO N(args) - 1 DO
				args[i] := Subst(e.args[i], mapping); IF args[i] = NIL THEN RETURN NIL END
			END;
			RETURN NewApp(e.name, args, e.sort)
		| e: Quant DO
			m1 := ObvMap.New();
			FOR j := 0 TO mapping.Slots() - 1 DO
				IF mapping.At(j, k, v, x) & (k^ # e.var.name^) THEN m1.Put(k^, v) END
			END;
			fv := FreeVars(e.body); IF fv = NIL THEN RETURN NIL END;
			used := ObvMap.New(); AddKeys(fv, used);
			capture := FALSE;
			FOR j := 0 TO m1.Slots() - 1 DO
				IF m1.At(j, k, v, x) THEN
					fv := FreeVars(v(Expr)); IF fv = NIL THEN RETURN NIL END;
					AddKeys(fv, used);
					IF fv.Has(e.var.name^) THEN capture := TRUE END
				END
			END;
			IF ~used.Has(e.var.name^) THEN used.Put(e.var.name^, NIL) END;
			IF capture THEN
				name := FreshName(e.var.name^, used);
				nv := NewVar(name, e.var.sort);
				renamed := Subst(e.body, Single(e.var.name^, nv)); IF renamed = NIL THEN RETURN NIL END;
				body := Subst(renamed, m1); IF body = NIL THEN RETURN NIL END;
				RETURN NewQuant(e.kind, nv, body)
			END;
			body := Subst(e.body, m1); IF body = NIL THEN RETURN NIL END;
			RETURN NewQuant(e.kind, e.var, body)
		ELSE RETURN e
		END
	END Subst;

	PROCEDURE ForallInstantiate* (e: Expr; term: Expr): Expr;
	(** forall_instantiate *)
		VAR q: Quant; s: Builder;
	BEGIN
		IF errKind # 0 THEN RETURN NIL END;
		IF ~IsForall(e) THEN RaiseS(valueError, "forall_elim requires a universally quantified formula"); RETURN NIL END;
		q := e(Quant);
		IF term.sort^ # q.var.sort^ THEN
			s := ObvStr.NewBuilder(); s.Add("forall_elim sort mismatch: "); s.AddStr(term.sort); s.Add(" substituted for ");
			s.AddStr(q.var.sort); Raise(valueError, s.Done()); RETURN NIL
		END;
		RETURN Subst(q.body, Single(q.var.name^, term))
	END ForallInstantiate;

	(* --- проверка сортов -------------------------------------------------- *)

	PROCEDURE TupleRepr* (s: Builder; l: A.Names);
	(** repr(tuple) строк: ('a', 'b'), ('a',), () *)
		VAR i: INTEGER;
	BEGIN
		s.Char("(");
		FOR i := 0 TO l.len - 1 DO IF i > 0 THEN s.Add(", ") END; s.Repr(l.Get(i)^) END;
		IF l.len = 1 THEN s.Char(",") END;
		s.Char(")")
	END TupleRepr;

	PROCEDURE Lookup (env: Map; bound: Bound; IN name: ARRAY OF CHAR): Str;
		VAR v: ANYPTR;
	BEGIN
		WHILE bound # NIL DO IF bound.name^ = name THEN RETURN bound.sort END; bound := bound.next END;
		IF env # NIL THEN RETURN GetS(env, name) END;
		RETURN NIL
	END Lookup;

	PROCEDURE Ret (e: App; IN sort: ARRAY OF CHAR): Str;
		VAR s: Builder;
	BEGIN
		IF e.sort^ # sort THEN
			s := ObvStr.NewBuilder(); s.Add("application "); s.Repr(e.name^); s.Add(" has sort tag "); s.AddStr(e.sort);
			s.Add(", expected "); s.Add(sort); Raise(valueError, s.Done()); RETURN NIL
		END;
		RETURN ObvStr.New(sort)
	END Ret;

	PROCEDURE AllAre (sorts: A.Names; IN s: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO sorts.len - 1 DO IF sorts.Get(i)^ # s THEN RETURN FALSE END END;
		RETURN TRUE
	END AllAre;

	PROCEDURE Are (sorts: A.Names; IN a, b, c: ARRAY OF CHAR; n: INTEGER): BOOLEAN;
	(* arg_sorts == [a, b, c][:n] *)
	BEGIN
		IF sorts.len # n THEN RETURN FALSE END;
		IF (n >= 1) & (sorts.Get(0)^ # a) THEN RETURN FALSE END;
		IF (n >= 2) & (sorts.Get(1)^ # b) THEN RETURN FALSE END;
		IF (n >= 3) & (sorts.Get(2)^ # c) THEN RETURN FALSE END;
		RETURN TRUE
	END Are;

	PROCEDURE TC (e: Expr; env: Map; bound: Bound; defs: Map): Str;
		VAR sorts, psorts: A.Names; i: INTEGER; t, ret: Str; s: Builder; nb: Bound; v: ANYPTR; d: Definition; name: Str;
	BEGIN
		IF errKind # 0 THEN RETURN NIL END;
		WITH e: IntConst DO
			IF e.sort^ # "Int" THEN RaiseS(valueError, "IntConst has a non-INT sort tag"); RETURN NIL END;
			RETURN intS
		| e: BoolConst DO
			IF e.sort^ # "Bool" THEN RaiseS(valueError, "BoolConst has a non-BOOL sort tag"); RETURN NIL END;
			RETURN boolS
		| e: Var DO
			t := Lookup(env, bound, e.name^);
			IF t = NIL THEN Raise(valueError, Msg("undeclared variable ", e.name^, "")); RETURN NIL END;
			IF t^ # e.sort^ THEN
				s := ObvStr.NewBuilder(); s.Add("variable "); s.Repr(e.name^); s.Add(" has sort "); s.AddStr(e.sort);
				s.Add(", expected "); s.AddStr(t); Raise(valueError, s.Done()); RETURN NIL
			END;
			RETURN e.sort
		| e: Quant DO
			IF e.sort^ # "Bool" THEN RaiseS(valueError, "quantifier must have sort BOOL"); RETURN NIL END;
			IF (e.kind^ # "forall") & (e.kind^ # "exists") THEN Raise(valueError, Msg("unknown quantifier ", e.kind^, "")); RETURN NIL END;
			IF ~IsSort(e.var.sort) THEN Raise(valueError, Msg("unknown sort ", e.var.sort^, "")); RETURN NIL END;
			NEW(nb); nb.name := e.var.name; nb.sort := e.var.sort; nb.next := bound;
			t := TC(e.body, env, nb, defs); IF t = NIL THEN RETURN NIL END;
			IF t^ # "Bool" THEN RaiseS(valueError, "quantifier body must be BOOL"); RETURN NIL END;
			RETURN boolS
		| e: App DO
			name := e.name;
			sorts := A.NewNames();
			FOR i := 0 TO N(e.args) - 1 DO
				t := TC(e.args[i], env, bound, defs); IF t = NIL THEN RETURN NIL END;
				sorts.Add(t)
			END;
			IF (name^ = "and") OR (name^ = "or") THEN
				IF sorts.len = 0 THEN Raise(valueError, Cat(name^, " needs at least one argument", "", "")); RETURN NIL END;
				IF ~AllAre(sorts, "Bool") THEN Raise(valueError, Cat(name^, " expects BOOL arguments", "", "")); RETURN NIL END;
				RETURN Ret(e, "Bool")
			ELSIF name^ = "not" THEN
				IF ~Are(sorts, "Bool", "", "", 1) THEN RaiseS(valueError, "not expects one BOOL argument"); RETURN NIL END;
				RETURN Ret(e, "Bool")
			ELSIF name^ = "=>" THEN
				IF ~Are(sorts, "Bool", "Bool", "", 2) THEN RaiseS(valueError, "=> expects two BOOL arguments"); RETURN NIL END;
				RETURN Ret(e, "Bool")
			ELSIF name^ = "=" THEN
				IF (sorts.len # 2) OR (sorts.Get(0)^ # sorts.Get(1)^) THEN RaiseS(valueError, "= expects two arguments of the same sort"); RETURN NIL END;
				RETURN Ret(e, "Bool")
			ELSIF (name^ = "<") OR (name^ = "<=") OR (name^ = ">") OR (name^ = ">=") THEN
				IF ~Are(sorts, "Int", "Int", "", 2) THEN Raise(valueError, Cat(name^, " expects two INT arguments", "", "")); RETURN NIL END;
				RETURN Ret(e, "Bool")
			ELSIF (name^ = "+") OR (name^ = "*") THEN
				IF (sorts.len < 2) OR ~AllAre(sorts, "Int") THEN Raise(valueError, Cat(name^, " expects at least two INT arguments", "", "")); RETURN NIL END;
				RETURN Ret(e, "Int")
			ELSIF name^ = "-" THEN
				IF (sorts.len < 1) OR (sorts.len > 2) OR ~AllAre(sorts, "Int") THEN RaiseS(valueError, "- expects one or two INT arguments"); RETURN NIL END;
				RETURN Ret(e, "Int")
			ELSIF (name^ = "div") OR (name^ = "mod") THEN
				IF ~Are(sorts, "Int", "Int", "", 2) THEN Raise(valueError, Cat(name^, " expects two INT arguments", "", "")); RETURN NIL END;
				RETURN Ret(e, "Int")
			ELSIF name^ = "select" THEN
				IF ~Are(sorts, "ArrayIntInt", "Int", "", 2) THEN RaiseS(valueError, "select expects (ArrayIntInt, Int)"); RETURN NIL END;
				RETURN Ret(e, "Int")
			ELSIF name^ = "store" THEN
				IF ~Are(sorts, "ArrayIntInt", "Int", "Int", 3) THEN RaiseS(valueError, "store expects (ArrayIntInt, Int, Int)"); RETURN NIL END;
				RETURN Ret(e, "ArrayIntInt")
			ELSIF name^ = "len" THEN
				IF ~Are(sorts, "ArrayIntInt", "", "", 1) THEN RaiseS(valueError, "len expects an ArrayIntInt"); RETURN NIL END;
				RETURN Ret(e, "Int")
			END;
			IF defs # NIL THEN v := defs.Get(name^) ELSE v := NIL END;
			IF v # NIL THEN
				d := v(Definition);
				psorts := A.NewNames(); FOR i := 0 TO NV(d.params) - 1 DO psorts.Add(d.params[i].sort) END;
				ret := d.retSort;
				i := 0;
				IF psorts.len = sorts.len THEN WHILE (i < sorts.len) & (sorts.Get(i)^ = psorts.Get(i)^) DO INC(i) END END;
				IF (psorts.len # sorts.len) OR (i < sorts.len) THEN
					s := ObvStr.NewBuilder(); s.Add("definition "); s.Repr(name^); s.Add(" expects "); TupleRepr(s, psorts);
					s.Add(", got "); TupleRepr(s, sorts); Raise(valueError, s.Done()); RETURN NIL
				END;
				IF e.sort^ # ret^ THEN
					s := ObvStr.NewBuilder(); s.Add("definition "); s.Repr(name^); s.Add(" has result sort "); s.AddStr(ret);
					s.Add(", got "); s.AddStr(e.sort); Raise(valueError, s.Done()); RETURN NIL
				END;
				RETURN Ret(e, ret^)
			END;
			Raise(valueError, Msg("unknown function ", name^, "")); RETURN NIL
		END
	END TC;

	PROCEDURE TypecheckExpr* (e: Expr; env: Map; defs: Map): Str;
	(** typecheck_expr(e, env, definitions): сорт или NIL (ошибка) *)
	BEGIN
		RETURN TC(e, env, NIL, defs)
	END TypecheckExpr;

	PROCEDURE TypecheckFormula* (e: Expr; env: Map; defs: Map): BOOLEAN;
	(** typecheck_formula *)
		VAR t: Str;
	BEGIN
		t := TC(e, env, NIL, defs); IF t = NIL THEN RETURN FALSE END;
		IF t^ # "Bool" THEN RaiseS(valueError, "formula must have sort BOOL"); RETURN FALSE END;
		RETURN TRUE
	END TypecheckFormula;

	(* --- определения и развёртка ----------------------------------------- *)

	PROCEDURE IsBuiltin* (IN name: ARRAY OF CHAR): BOOLEAN;
	(** name in _BUILTIN_NAMES *)
	BEGIN
		RETURN (name = "and") OR (name = "or") OR (name = "not") OR (name = "=>") OR (name = "=") OR (name = "+")
			OR (name = "-") OR (name = "*") OR (name = "div") OR (name = "mod") OR (name = "<") OR (name = "<=")
			OR (name = ">") OR (name = ">=") OR (name = "select") OR (name = "store") OR (name = "len")
	END IsBuiltin;

	PROCEDURE CalledUserNames (e: Expr; defs, out: Map);
		VAR i: INTEGER;
	BEGIN
		WITH e: App DO
			IF defs.Has(e.name^) & ~out.Has(e.name^) THEN out.Put(e.name^, NIL) END;
			FOR i := 0 TO N(e.args) - 1 DO CalledUserNames(e.args[i], defs, out) END
		| e: Quant DO CalledUserNames(e.body, defs, out)
		ELSE
		END
	END CalledUserNames;

	PROCEDURE Dfs (IN name: ARRAY OF CHAR; used, visiting, done: Map);
		VAR v: ANYPTR; callees: Map; j: INTEGER; k: ObvMap.Key; x: LONGINT; w: ANYPTR; b: BOOLEAN;
	BEGIN
		IF (errKind # 0) OR done.Has(name) THEN RETURN END;
		IF visiting.Has(name) THEN Raise(valueError, Msg("recursive definition cycle involving ", name, "")); RETURN END;
		visiting.Put(name, NIL);
		v := used.Get(name);
		IF v # NIL THEN
			callees := v(Map);
			FOR j := 0 TO callees.Slots() - 1 DO
				IF callees.At(j, k, w, x) THEN Dfs(k^, used, visiting, done) END
			END
		END;
		b := visiting.Delete(name);
		done.Put(name, NIL)
	END Dfs;

	PROCEDURE ValidateDefinitions* (defs: A.List): Map;
	(** validate_definitions: имя -> Definition в порядке списка; NIL при ошибке *)
		VAR result, used, visiting, done, env, free, names: Map; i, j: INTEGER; d: Definition; k: ObvMap.Key;
			v: ANYPTR; x: LONGINT; t: Str; s: Builder;
	BEGIN
		IF errKind # 0 THEN RETURN NIL END;
		result := ObvMap.New();
		FOR i := 0 TO defs.len - 1 DO
			d := defs.Get(i)(Definition);
			IF IsBuiltin(d.name^) THEN Raise(valueError, Msg("definition name ", d.name^, " conflicts with a builtin")); RETURN NIL END;
			IF result.Has(d.name^) THEN Raise(valueError, Msg("duplicate definition ", d.name^, "")); RETURN NIL END;
			result.Put(d.name^, d)
		END;
		used := ObvMap.New();
		FOR j := 0 TO result.Slots() - 1 DO
			IF result.At(j, k, v, x) THEN names := ObvMap.New(); CalledUserNames(v(Definition).body, result, names); used.Put(k^, names) END
		END;
		visiting := ObvMap.New(); done := ObvMap.New();
		FOR j := 0 TO result.Slots() - 1 DO
			IF result.At(j, k, v, x) THEN Dfs(k^, used, visiting, done) END
		END;
		IF errKind # 0 THEN RETURN NIL END;
		FOR j := 0 TO result.Slots() - 1 DO
			IF result.At(j, k, v, x) THEN
				d := v(Definition);
				env := ObvMap.New();
				FOR i := 0 TO NV(d.params) - 1 DO
					IF env.Has(d.params[i].name^) THEN Raise(valueError, Msg("duplicate parameter in definition ", d.name^, "")); RETURN NIL END;
					env.Put(d.params[i].name^, NIL)
				END;
				env := ObvMap.New();
				FOR i := 0 TO NV(d.params) - 1 DO PutS(env, d.params[i].name^, d.params[i].sort) END;
				t := TC(d.body, env, NIL, result); IF t = NIL THEN RETURN NIL END;
				IF t^ # d.retSort^ THEN
					s := ObvStr.NewBuilder(); s.Add("definition "); s.Repr(d.name^); s.Add(" declares "); s.AddStr(d.retSort);
					s.Add(", body has "); s.AddStr(t); Raise(valueError, s.Done()); RETURN NIL
				END;
				free := FreeVars(d.body); IF free = NIL THEN RETURN NIL END;
				FOR i := 0 TO free.Slots() - 1 DO
					IF free.At(i, k, v, x) THEN
						IF ~env.Has(k^) THEN
							s := ObvStr.NewBuilder(); s.Add("definition "); s.Repr(d.name^); s.Add(" has free variable "); s.Repr(k^);
							Raise(valueError, s.Done()); RETURN NIL
						END;
						IF GetS(env, k^)^ # v(Box).s^ THEN
							s := ObvStr.NewBuilder(); s.Add("definition "); s.Repr(d.name^); s.Add(": conflicting sort for "); s.Repr(k^);
							Raise(valueError, s.Done()); RETURN NIL
						END
					END
				END
			END
		END;
		RETURN result
	END ValidateDefinitions;

	PROCEDURE UnfoldF (e: Expr; defs: Map; fuel: INTEGER): Expr;
		VAR args: Exprs; i: INTEGER; v: ANYPTR; d: Definition; mapping: Map; body: Expr; s: Builder;
	BEGIN
		IF errKind # 0 THEN RETURN NIL END;
		IF fuel <= 0 THEN RaiseS(valueError, "definition unfolding exceeded fuel (recursive definition?)"); RETURN NIL END;
		WITH e: Quant DO
			body := UnfoldF(e.body, defs, fuel - 1); IF body = NIL THEN RETURN NIL END;
			RETURN NewQuant(e.kind, e.var, body)
		| e: App DO
			IF N(e.args) > 0 THEN NEW(args, N(e.args)) ELSE args := NIL END;
			FOR i := 0 TO N(args) - 1 DO
				args[i] := UnfoldF(e.args[i], defs, fuel - 1); IF args[i] = NIL THEN RETURN NIL END
			END;
			IF defs # NIL THEN v := defs.Get(e.name^) ELSE v := NIL END;
			IF v = NIL THEN RETURN NewApp(e.name, args, e.sort) END;
			d := v(Definition);
			IF N(args) # NV(d.params) THEN
				s := ObvStr.NewBuilder(); s.Add("definition "); s.Repr(e.name^); s.Add(" expects "); s.Int(NV(d.params));
				s.Add(" args, got "); s.Int(N(args)); Raise(valueError, s.Done()); RETURN NIL
			END;
			mapping := ObvMap.New();
			FOR i := 0 TO N(args) - 1 DO mapping.Put(d.params[i].name^, args[i]) END;
			body := Subst(d.body, mapping); IF body = NIL THEN RETURN NIL END;
			RETURN UnfoldF(body, defs, fuel - 1)
		ELSE RETURN e
		END
	END UnfoldF;

	PROCEDURE Unfold* (e: Expr; defs: Map): Expr;
	(** unfold(expr, definitions): NIL при ошибке *)
	BEGIN
		RETURN UnfoldF(e, defs, 1000)
	END Unfold;

	PROCEDURE ContainsQuantifier* (e: Expr): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		WITH e: Quant DO RETURN TRUE
		| e: App DO
			FOR i := 0 TO N(e.args) - 1 DO IF ContainsQuantifier(e.args[i]) THEN RETURN TRUE END END;
			RETURN FALSE
		ELSE RETURN FALSE
		END
	END ContainsQuantifier;

	PROCEDURE CountNodes* (e: Expr): INTEGER;
	(** count_nodes = count_formula_nodes *)
		VAR i, n: INTEGER;
	BEGIN
		WITH e: App DO
			n := 1; FOR i := 0 TO N(e.args) - 1 DO INC(n, CountNodes(e.args[i])) END;
			RETURN n
		| e: Quant DO RETURN 1 + CountNodes(e.body)
		ELSE RETURN 1
		END
	END CountNodes;

	(* --- SMT-LIB ---------------------------------------------------------- *)

	PROCEDURE SmtInt* (s: Builder; x: LONGINT);
	BEGIN
		IF x >= 0 THEN s.Int(x)
		ELSIF x = MIN(LONGINT) THEN s.Add("(- 9223372036854775808)")
		ELSE s.Add("(- "); s.Int(-x); s.Char(")")
		END
	END SmtInt;

	PROCEDURE Sanitized* (IN prefix, name: ARRAY OF CHAR): Str;
	(** prefix + re.sub(r"[^A-Za-z0-9_]", "_", name) *)
		VAR s: Builder; i: INTEGER; ch: CHAR;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add(prefix); i := 0;
		WHILE (i < LEN(name)) & (name[i] # 0X) DO
			ch := name[i];
			IF (ch >= "A") & (ch <= "Z") OR (ch >= "a") & (ch <= "z") OR (ch >= "0") & (ch <= "9") OR (ch = "_") THEN s.Char(ch)
			ELSE s.Char("_")
			END;
			INC(i)
		END;
		RETURN s.Done()
	END Sanitized;

	PROCEDURE SmtOf (e: Expr; names: Map; used: Map): Str;
		VAR s: Builder; base, name, t, srt: Str; counter, i: INTEGER; used2, names2: Map; args: A.Names; v: ANYPTR;
	BEGIN
		IF errKind # 0 THEN RETURN NIL END;
		s := ObvStr.NewBuilder();
		WITH e: IntConst DO SmtInt(s, e.value); RETURN s.Done()
		| e: BoolConst DO IF e.value THEN RETURN ObvStr.New("true") ELSE RETURN ObvStr.New("false") END
		| e: Var DO
			t := GetS(names, e.name^);
			IF t = NIL THEN Raise(valueError, Msg("missing SMT name for variable ", e.name^, "")); RETURN NIL END;
			RETURN t
		| e: Quant DO
			base := Sanitized("q_", e.var.name^); name := base; counter := 1;
			WHILE used.Has(name^) DO
				s.Clear; s.AddStr(base); s.Char("_"); s.Int(counter); name := s.Done(); INC(counter)
			END;
			used2 := CopyMap(used); used2.Put(name^, NIL);
			names2 := CopyMap(names); PutS(names2, e.var.name^, name);
			srt := SmtSort(e.var.sort); IF srt = NIL THEN RETURN NIL END;
			t := SmtOf(e.body, names2, used2); IF t = NIL THEN RETURN NIL END;
			s.Clear; s.Char("("); s.AddStr(e.kind); s.Add(" (("); s.AddStr(name); s.Char(" "); s.AddStr(srt); s.Add(")) ");
			s.AddStr(t); s.Char(")");
			RETURN s.Done()
		| e: App DO
			args := A.NewNames();
			FOR i := 0 TO N(e.args) - 1 DO
				t := SmtOf(e.args[i], names, used); IF t = NIL THEN RETURN NIL END;
				args.Add(t)
			END;
			name := e.name;
			IF (name^ = "and") OR (name^ = "or") OR (name^ = "+") OR (name^ = "*") THEN
				IF args.len = 0 THEN
					IF name^ = "and" THEN RETURN ObvStr.New("true") ELSIF name^ = "or" THEN RETURN ObvStr.New("false") END;
					RETURN ObvStr.New("")
				END
			ELSIF ~(IsBuiltin(name^)) THEN
				Raise(valueError, Msg("unknown function in unfolded formula: ", name^, "")); RETURN NIL
			END;
			s.Char("("); s.AddStr(name); s.Char(" ");
			FOR i := 0 TO args.len - 1 DO IF i > 0 THEN s.Char(" ") END; s.AddStr(args.Get(i)) END;
			s.Char(")");
			RETURN s.Done()
		END
	END SmtOf;

	PROCEDURE SmtOfExpr* (e: Expr; names: Map): Str;
	(** smt_of_expr(expr, var_names): имя -> SMT-имя (Str) *)
		VAR used: Map; j: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		used := ObvMap.New();
		FOR j := 0 TO names.Slots() - 1 DO IF names.At(j, k, v, x) THEN used.Put(v(Box).s^, NIL) END END;
		RETURN SmtOf(e, names, used)
	END SmtOfExpr;

	(* --- запись и ключ ---------------------------------------------------- *)

	PROCEDURE StrOf (e: Expr; s: Builder);
		VAR i: INTEGER; name: Str;
	BEGIN
		WITH e: IntConst DO s.Int(e.value)
		| e: BoolConst DO IF e.value THEN s.Add("true") ELSE s.Add("false") END
		| e: Var DO s.AddStr(e.name); s.Char(":"); s.AddStr(e.sort)
		| e: Quant DO s.AddStr(e.kind); s.Char(" "); s.AddStr(e.var.name); s.Char(":"); s.AddStr(e.var.sort); s.Add(". "); StrOf(e.body, s)
		| e: App DO
			name := e.name;
			IF (name^ = "not") & (N(e.args) = 1) THEN s.Char("~"); StrOf(e.args[0], s)
			ELSIF (name^ = "and") OR (name^ = "or") OR (name^ = "=>") THEN
				s.Char("(");
				FOR i := 0 TO N(e.args) - 1 DO
					IF i > 0 THEN IF name^ = "and" THEN s.Add(" & ") ELSIF name^ = "or" THEN s.Add(" | ") ELSE s.Add(" -> ") END END;
					StrOf(e.args[i], s)
				END;
				s.Char(")")
			ELSIF (name^ = "+") OR (name^ = "-") OR (name^ = "*") OR (name^ = "<") OR (name^ = "<=") OR (name^ = ">")
				OR (name^ = ">=") OR (name^ = "=") OR (name^ = "div") OR (name^ = "mod") THEN
				IF (name^ = "-") & (N(e.args) = 1) THEN s.Char("-"); StrOf(e.args[0], s)
				ELSE
					s.Char("(");
					FOR i := 0 TO N(e.args) - 1 DO IF i > 0 THEN s.Char(" "); s.AddStr(name); s.Char(" ") END; StrOf(e.args[i], s) END;
					s.Char(")")
				END
			ELSE
				s.AddStr(name); s.Char("(");
				FOR i := 0 TO N(e.args) - 1 DO IF i > 0 THEN s.Add(", ") END; StrOf(e.args[i], s) END;
				s.Char(")")
			END
		END
	END StrOf;

	PROCEDURE ExprStr* (e: Expr): Str;
	(** expr_str *)
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); StrOf(e, s); RETURN s.Done()
	END ExprStr;

	PROCEDURE JStr (s: Builder; str: Str);
	(* строка JSON, ensure_ascii=False *)
		VAR i: INTEGER; ch: CHAR;
	BEGIN
		s.Char('"'); i := 0;
		WHILE str[i] # 0X DO
			ch := str[i];
			IF ch = '"' THEN s.Add('\"') ELSIF ch = "\" THEN s.Add("\\")
			ELSIF ch = 0AX THEN s.Add("\n") ELSIF ch = 0DX THEN s.Add("\r") ELSIF ch = 09X THEN s.Add("\t")
			ELSIF ch = 08X THEN s.Add("\b") ELSIF ch = 0CX THEN s.Add("\f")
			ELSIF ch < " " THEN s.Add("\u"); s.Hex(ORD(ch), TRUE, 4)
			ELSE s.Char(ch)
			END;
			INC(i)
		END;
		s.Char('"')
	END JStr;

	PROCEDURE KeyOf (e: Expr; s: Builder);
	(* canonical_json(expr_to_dict(e)): ключи по алфавиту *)
		VAR i: INTEGER;
	BEGIN
		WITH e: IntConst DO s.Add('{"node":"int","value":'); s.Int(e.value); s.Char("}")
		| e: BoolConst DO s.Add('{"node":"bool","value":'); IF e.value THEN s.Add("true") ELSE s.Add("false") END; s.Char("}")
		| e: Var DO s.Add('{"name":'); JStr(s, e.name); s.Add(',"node":"var","sort":'); JStr(s, e.sort); s.Char("}")
		| e: App DO
			s.Add('{"args":[');
			FOR i := 0 TO N(e.args) - 1 DO IF i > 0 THEN s.Char(",") END; KeyOf(e.args[i], s) END;
			s.Add('],"name":'); JStr(s, e.name); s.Add(',"node":"app","sort":'); JStr(s, e.sort); s.Char("}")
		| e: Quant DO
			s.Add('{"body":'); KeyOf(e.body, s); s.Add(',"kind":'); JStr(s, e.kind); s.Add(',"node":"quant","var":{"name":');
			JStr(s, e.var.name); s.Add(',"sort":'); JStr(s, e.var.sort); s.Add("}}")
		END
	END KeyOf;

	PROCEDURE FormulaKey* (e: Expr): Str;
	(** formula_key *)
		VAR s: Builder;
	BEGIN
		s := ObvStr.NewBuilder(); KeyOf(e, s); RETURN s.Done()
	END FormulaKey;

	PROCEDURE SameFormula* (a, b: Expr): BOOLEAN;
	(** formula_key(a) == formula_key(b) *)
	BEGIN
		RETURN FormulaKey(a)^ = FormulaKey(b)^
	END SameFormula;

BEGIN
	intS := ObvStr.New("Int"); boolS := ObvStr.New("Bool"); arrS := ObvStr.New("ArrayIntInt");
	errKind := 0; errMsg := NIL
END ObvFol.
