MODULE ObvSpecFol;
(** Формальные определения помощников спецификации для передачи цели (spec_fol.py, M7):
	тело помощника (AllLess, IsSorted, ...) переводится в ObvFol.Definition, чтобы
	агент видел вызов AllLess(a, lo, key) вместе с определением, а ядро раскрывало
	его само. Любая непереводимая конструкция — отказ для всего модуля (как
	ValueError в Python: тогда spec_definitions = [] и именованные вызовы выключены). *)

	IMPORT ObvStr, ObvMap, F := ObvFol, A := ObvAst, T := ObvTypes, C := ObvSemCore;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;

	PROCEDURE IsBuiltin (IN name: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (name = "and") OR (name = "or") OR (name = "not") OR (name = "=>") OR (name = "=") OR (name = "+")
			OR (name = "-") OR (name = "*") OR (name = "div") OR (name = "mod") OR (name = "select") OR (name = "store")
			OR (name = "len") OR (name = "<") OR (name = "<=") OR (name = ">") OR (name = ">=")
	END IsBuiltin;

	PROCEDURE SortOf (t: T.Type): Str;
	(* _sort_of_type; NIL — не переводится *)
	BEGIN
		IF t = NIL THEN RETURN NIL END;
		IF (t IS T.Prim) & (t.kind = T.int) THEN RETURN F.intS END;
		IF (t IS T.Prim) & (t.kind = T.bool) THEN RETURN F.boolS END;
		IF (t IS T.Array) & (t(T.Array).elem # NIL) & (t(T.Array).elem.kind = T.int) THEN RETURN F.arrS END;
		RETURN NIL
	END SortOf;

	PROCEDURE Translate (e: A.Expr; env, consts, fns: Map): F.Expr;
	(* _translate_expr; NIL — отказ *)
		VAR l, r, x: F.Expr; i: INTEGER; cv: ANYPTR; c: C.ConstValue; name, srt: Str; args: A.List; fn: ANYPTR;
			env2: Map; q: A.QuantExpr; dom, body: F.Expr; op: Str;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.IntLit DO RETURN F.NewInt(e.value)
		| e: A.BoolLit DO RETURN F.NewBool(e.value)
		| e: A.Ident DO
			srt := F.GetS(env, e.name^);
			IF srt # NIL THEN RETURN F.NewVar(e.name, srt) END;
			cv := consts.Get(e.name^);
			IF (cv # NIL) & (cv IS C.ConstValue) THEN
				c := cv(C.ConstValue);
				IF c.type.kind = T.int THEN RETURN F.NewInt(c.int)
				ELSIF c.type.kind = T.bool THEN RETURN F.NewBool(c.int # 0)
				END
			END;
			RETURN NIL
		| e: A.Index DO
			l := Translate(e.base, env, consts, fns); IF l = NIL THEN RETURN NIL END;
			r := Translate(e.index, env, consts, fns); IF r = NIL THEN RETURN NIL END;
			RETURN F.App2("select", l, r, F.intS)
		| e: A.CallExpr DO
			IF ~(e.callee IS A.Ident) THEN RETURN NIL END;
			name := e.callee(A.Ident).name;
			args := A.NewList();
			FOR i := 0 TO e.args.len - 1 DO
				x := Translate(e.args.Get(i)(A.Expr), env, consts, fns); IF x = NIL THEN RETURN NIL END;
				args.Add(x)
			END;
			IF name^ = "LEN" THEN
				IF args.len # 1 THEN RETURN NIL END;
				RETURN F.NewApp(ObvStr.New("len"), F.ArgsOf(args), F.intS)
			END;
			fn := fns.Get(name^);
			IF fn # NIL THEN
				IF IsBuiltin(name^) THEN RETURN NIL END;
				srt := SortOf(fn(C.SpecFunction).ret); IF srt = NIL THEN RETURN NIL END;
				RETURN F.NewApp(name, F.ArgsOf(args), srt)
			END;
			RETURN NIL
		| e: A.BinOp DO
			l := Translate(e.left, env, consts, fns); IF l = NIL THEN RETURN NIL END;
			r := Translate(e.right, env, consts, fns); IF r = NIL THEN RETURN NIL END;
			op := e.op;
			IF op^ = "&" THEN RETURN F.App2("and", l, r, F.boolS)
			ELSIF (op^ = "|") OR (op^ = "OR") THEN RETURN F.App2("or", l, r, F.boolS)
			ELSIF op^ = "->" THEN RETURN F.App2("=>", l, r, F.boolS)
			ELSIF op^ = "=" THEN RETURN F.App2("=", l, r, F.boolS)
			ELSIF op^ = "#" THEN RETURN F.App1("not", F.App2("=", l, r, F.boolS), F.boolS)
			ELSIF (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN RETURN F.App2(op^, l, r, F.boolS)
			ELSIF (op^ = "+") OR (op^ = "-") OR (op^ = "*") THEN RETURN F.App2(op^, l, r, F.intS)
			ELSIF op^ = "DIV" THEN RETURN F.App2("div", l, r, F.intS)
			ELSIF op^ = "MOD" THEN RETURN F.App2("mod", l, r, F.intS)
			END;
			RETURN NIL
		| e: A.UnOp DO
			x := Translate(e.operand, env, consts, fns); IF x = NIL THEN RETURN NIL END;
			IF e.op^ = "-" THEN RETURN F.App1("-", x, F.intS)
			ELSIF e.op^ = "~" THEN RETURN F.App1("not", x, F.boolS)
			END;
			RETURN NIL
		| e: A.QuantExpr DO
			q := e; env2 := F.CopyMap(env);
			FOR i := 0 TO q.vars.len - 1 DO F.PutS(env2, q.vars.Get(i)^, F.intS) END;
			dom := Translate(q.domain, env2, consts, fns); IF dom = NIL THEN RETURN NIL END;
			body := Translate(q.body, env2, consts, fns); IF body = NIL THEN RETURN NIL END;
			IF q.kind^ = "forall" THEN
				x := F.App2("=>", dom, body, F.boolS);
				FOR i := q.vars.len - 1 TO 0 BY -1 DO x := F.Forall(F.NewVar(q.vars.Get(i), F.intS), x) END
			ELSIF q.kind^ = "exists" THEN
				x := F.App2("and", dom, body, F.boolS);
				FOR i := q.vars.len - 1 TO 0 BY -1 DO x := F.Exists(F.NewVar(q.vars.Get(i), F.intS), x) END
			ELSE RETURN NIL
			END;
			RETURN x
		ELSE RETURN NIL
		END
	END Translate;

	PROCEDURE Definitions* (fns, consts: Map): A.List;
	(** spec_function_definitions: определения всех помощников модуля в порядке объявления;
		NIL — какой-то помощник не переводится или определения неверны (состояние ObvFol очищено) *)
		VAR l: A.List; j, i, n: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; fn: C.SpecFunction; env: Map;
			params: F.Vars; prm: T.Param; srt, ret: Str; body: F.Expr; m: Map;
	BEGIN
		l := A.NewList();
		FOR j := 0 TO fns.Slots() - 1 DO
			IF fns.At(j, k, v, x) THEN
				IF IsBuiltin(k^) THEN RETURN NIL END;
				fn := v(C.SpecFunction); env := ObvMap.New();
				n := fn.params.len;
				IF n > 0 THEN NEW(params, n) ELSE params := NIL END;
				FOR i := 0 TO n - 1 DO
					prm := fn.params.Get(i)(T.Param); srt := SortOf(prm.type); IF srt = NIL THEN RETURN NIL END;
					F.PutS(env, prm.name^, srt); params[i] := F.NewVar(prm.name, srt)
				END;
				body := Translate(fn.body, env, consts, fns); IF body = NIL THEN RETURN NIL END;
				ret := SortOf(fn.ret); IF ret = NIL THEN RETURN NIL END;
				l.Add(F.NewDefinition(ObvStr.New(k^), params, ret, body))
			END
		END;
		m := F.ValidateDefinitions(l);
		IF m = NIL THEN F.Clear; RETURN NIL END;
		RETURN l
	END Definitions;

END ObvSpecFol.
