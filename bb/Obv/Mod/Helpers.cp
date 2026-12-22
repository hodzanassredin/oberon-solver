MODULE ObvHelpers;
(** Процедуры-помощники спецификаций (helpers.py): проверка чистоты,
	завершимости и формы, вывод определения из кода (без цикла — выражение
	RETURN с подстановкой присваиваний; один WHILE — рекурсивная H$loop). *)

	IMPORT ObvStr, ObvMap, ObvErrors, A := ObvAst, T := ObvTypes, C := ObvSemCore, ObvPrinter;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;

		DerivedLoop* = POINTER TO RECORD
			loopVars*: A.Names;
			loopVarTypes*: A.List;	(** T.Type *)
			init*: A.List;
			cond*: A.Expr;
			updates*: A.List;
			result*: A.Expr;
			loopParams*: A.Names
		END;

		HelperInfo* = POINTER TO RECORD
			name*: Str;
			derivedBody*: A.Expr;
			derivedLoop*: DerivedLoop;
			derivedText*: Str;
			calls*: Map	(** множество имён *)
		END;

		Ctx = RECORD
			name: Str;
			allowed, helperNames, calls, unassigned: Map
		END;

	PROCEDURE IsPureBuiltin (IN n: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN (n = "LEN") OR (n = "ORD") OR (n = "ODD") OR (n = "ABS") OR (n = "ASR") OR (n = "LSL")
	END IsPureBuiltin;

	PROCEDURE Fail (VAR c: Ctx; IN a: ARRAY OF CHAR; IN b: ARRAY OF CHAR; line, col: INTEGER);
	(* f"helper {name!r}" + a ... *)
		VAR x: ObvStr.Builder;
	BEGIN
		x := ObvStr.NewBuilder(); x.Add(a); x.Repr(c.name^); x.Add(b); T.FailB(x, line, col)
	END Fail;

	PROCEDURE FreeIdents* (e: A.Expr; out: Map);
	(** free_idents: прочитанные идентификаторы (без имён вызываемых) *)
		VAR i: INTEGER;
	BEGIN
		WITH e: A.Ident DO C.Incl(out, e.name)
		| e: A.Index DO FreeIdents(e.base, out); FreeIdents(e.index, out)
		| e: A.Field DO FreeIdents(e.base, out)
		| e: A.CallExpr DO FOR i := 0 TO e.args.len - 1 DO FreeIdents(e.args.Get(i)(A.Expr), out) END
		| e: A.BinOp DO FreeIdents(e.left, out); FreeIdents(e.right, out)
		| e: A.UnOp DO FreeIdents(e.operand, out)
		ELSE
		END
	END FreeIdents;

	PROCEDURE Subst (VAR c: Ctx; e: A.Expr; env: Map): A.Expr;
		VAR v: ANYPTR; ix: A.Index; f: A.Field; ce: A.CallExpr; i: INTEGER; x: ObvStr.Builder; r: A.Expr;
	BEGIN
		IF ~T.Ok() THEN RETURN e END;
		WITH e: A.IntLit DO RETURN e
		| e: A.BoolLit DO RETURN e
		| e: A.Ident DO
			v := env.Get(e.name^);
			IF v # NIL THEN RETURN v(A.Expr) END;
			IF c.unassigned.Has(e.name^) THEN
				x := ObvStr.NewBuilder(); x.Add("helper "); x.Repr(c.name^); x.Add(": local "); x.Repr(e.name^);
				x.Add(" is used before it is assigned"); T.FailB(x, e.line, e.col)
			END;
			RETURN e
		| e: A.Index DO
			NEW(ix); ix.base := Subst(c, e.base, env); ix.index := Subst(c, e.index, env); A.SetPos(ix, e.line, e.col); RETURN ix
		| e: A.Field DO
			NEW(f); f.base := Subst(c, e.base, env); f.name := e.name; A.SetPos(f, e.line, e.col); RETURN f
		| e: A.CallExpr DO
			NEW(ce); ce.callee := e.callee; ce.args := A.NewList(); A.SetPos(ce, e.line, e.col);
			FOR i := 0 TO e.args.len - 1 DO ce.args.Add(Subst(c, e.args.Get(i)(A.Expr), env)) END;
			RETURN ce
		| e: A.BinOp DO
			r := Subst(c, e.left, env);
			RETURN A.NewBinOp(e.op, r, Subst(c, e.right, env), e.line, e.col)
		| e: A.UnOp DO RETURN A.NewUnOp(e.op, Subst(c, e.operand, env), e.line, e.col)
		ELSE
			Fail(c, "helper ", ": unsupported expression in helper code", e.line, e.col); RETURN e
		END
	END Subst;

	PROCEDURE Pure (VAR c: Ctx; e: A.Expr);
		VAR i: INTEGER; callee: A.Expr; x: ObvStr.Builder; n: Str;
	BEGIN
		IF ~T.Ok() THEN RETURN END;
		WITH e: A.IntLit DO
		| e: A.BoolLit DO
		| e: A.Ident DO
			IF ~c.allowed.Has(e.name^) THEN
				x := ObvStr.NewBuilder(); x.Add("helper "); x.Repr(c.name^); x.Add(" is not pure: it reads "); x.Repr(e.name^);
				x.Add(", which is not a parameter, local variable or constant (helpers may not read globals)");
				T.FailB(x, e.line, e.col)
			END
		| e: A.QuantExpr DO Fail(c, "helper ", ": quantifiers are not executable code", e.line, e.col)
		| e: A.Index DO Pure(c, e.base); Pure(c, e.index)
		| e: A.Field DO
			IF (e.base IS A.Ident) & (e.base(A.Ident).name^ = "SYSTEM") THEN
				Fail(c, "helper ", " is not pure: it uses SYSTEM", e.line, e.col); RETURN
			END;
			Pure(c, e.base)
		| e: A.CallExpr DO
			callee := e.callee;
			IF (callee IS A.Field) & (callee(A.Field).base IS A.Ident) & (callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
				x := ObvStr.NewBuilder(); x.Add("helper "); x.Repr(c.name^); x.Add(" is not pure: it uses SYSTEM.");
				x.AddStr(callee(A.Field).name); T.FailB(x, e.line, e.col); RETURN
			END;
			IF ~(callee IS A.Ident) THEN Fail(c, "helper ", ": unsupported call", e.line, e.col); RETURN END;
			n := callee(A.Ident).name;
			IF IsPureBuiltin(n^) THEN
				FOR i := 0 TO e.args.len - 1 DO Pure(c, e.args.Get(i)(A.Expr)) END;
				RETURN
			END;
			IF ~c.helperNames.Has(n^) THEN
				x := ObvStr.NewBuilder(); x.Add("helper "); x.Repr(c.name^); x.Add(" is not pure: it calls "); x.Repr(n^);
				x.Add(", which is not a helper (only the builtins ABS, ASR, LEN, LSL, ODD, ORD and other pure helper functions may be called)");
				T.FailB(x, e.line, e.col); RETURN
			END;
			C.Incl(c.calls, n);
			FOR i := 0 TO e.args.len - 1 DO Pure(c, e.args.Get(i)(A.Expr)) END
		| e: A.BinOp DO Pure(c, e.left); Pure(c, e.right)
		| e: A.UnOp DO Pure(c, e.operand)
		ELSE
			Fail(c, "helper ", ": unsupported expression", e.line, e.col)
		END
	END Pure;

	PROCEDURE Src (e: A.Expr; b: ObvStr.Builder);
		VAR err: ObvErrors.Error;
	BEGIN
		ObvPrinter.ExprToSource(e, b, err)
	END Src;

	PROCEDURE Analyze* (proc: C.ProcInfo; helperNames, consts: Map): HelperInfo;
	(** analyze_helper *)
		VAR c: Ctx; i, idx, k: INTEGER; prm: T.Param; ok: BOOLEAN; x, shape: ObvStr.Builder; key: ObvMap.Key; v: ANYPTR;
			lx: LONGINT; lv: C.VarInfo; body, loopBody, loops: A.List; retExpr, cond, result: A.Expr; s: A.Stmt;
			env, loopEnv, current, read: Map; h: HelperInfo; asg: A.Assign; loop: A.While; loopVars: A.Names;
			target: Str; updates, init: A.List; dl: DerivedLoop; outer, inner: ObvStr.Builder; loopName: Str;
			first: BOOLEAN; locals: Map;

		PROCEDURE ShapeErr (IN extra: ARRAY OF CHAR; line, col: INTEGER);
			VAR y: ObvStr.Builder;
		BEGIN
			y := ObvStr.NewBuilder(); y.Add("unsupported helper shape in "); y.Repr(c.name^);
			y.Add(": supported are (a) assignments to local variables followed by RETURN, and (b) assignments, one WHILE loop whose body is leading invariant ASSERTs plus assignments to locals, then RETURN");
			y.Add(extra); T.FailB(y, line, col)
		END ShapeErr;

		PROCEDURE CheckAssign (st: A.Stmt): A.Assign;
		BEGIN
			IF ~(st IS A.Assign) THEN ShapeErr("", st.line, st.col); RETURN NIL END;
			IF ~(st(A.Assign).target IS A.Ident) OR ~locals.Has(st(A.Assign).target(A.Ident).name^) THEN
				Fail(c, "helper ", " is not pure: it assigns to something other than a local variable", st.line, st.col);
				RETURN NIL
			END;
			Pure(c, st(A.Assign).value);
			RETURN st(A.Assign)
		END CheckAssign;

		PROCEDURE Sep (b: ObvStr.Builder);
		BEGIN
			IF ~first THEN b.Add(", ") END; first := FALSE
		END Sep;

	BEGIN
		c.name := proc.name; c.helperNames := helperNames; c.calls := C.NewSet();
		IF (proc.ret = NIL) OR ~(T.IsPrimKind(proc.ret, T.int) OR T.IsPrimKind(proc.ret, T.bool)) THEN
			Fail(c, "helper ", " must be a function returning INTEGER or BOOLEAN", proc.line, proc.col); RETURN NIL
		END;
		FOR i := 0 TO proc.params.len - 1 DO
			prm := proc.params.Get(i)(T.Param);
			IF prm.byVar THEN
				x := ObvStr.NewBuilder(); x.Add("helper "); x.Repr(c.name^); x.Add(" is not pure: VAR parameter "); x.Repr(prm.name^);
				x.Add(" (helpers take value parameters only)"); T.FailB(x, prm.line, prm.col); RETURN NIL
			END;
			ok := T.IsPrimKind(prm.type, T.int) OR T.IsPrimKind(prm.type, T.bool)
				OR (prm.type IS T.Array) & ((prm.type(T.Array).elem.kind = T.int) OR (prm.type(T.Array).elem.kind = T.char));
			IF ~ok THEN
				x := ObvStr.NewBuilder(); x.Add("helper "); x.Repr(c.name^); x.Add(": parameter "); x.Repr(prm.name^);
				x.Add(" must be INTEGER, BOOLEAN or an array of INTEGER or CHAR"); T.FailB(x, prm.line, prm.col); RETURN NIL
			END
		END;
		IF (proc.contract.requires.len > 0) OR (proc.contract.ensures.len > 0) THEN
			Fail(c, "helper ", " must not have requires/ensures: its meaning is its code (state the intended meaning with '(*@ definition: ... *)')", proc.line, proc.col);
			RETURN NIL
		END;
		locals := proc.locals;
		FOR i := 0 TO locals.Slots() - 1 DO
			IF locals.At(i, key, v, lx) THEN
				lv := v(C.VarInfo);
				IF ~(T.IsPrimKind(lv.type, T.int) OR T.IsPrimKind(lv.type, T.bool)) THEN
					x := ObvStr.NewBuilder(); x.Add("helper "); x.Repr(c.name^); x.Add(": local "); x.Repr(lv.name^);
					x.Add(" must be INTEGER or BOOLEAN"); T.FailB(x, lv.line, lv.col); RETURN NIL
				END
			END
		END;
		c.allowed := C.NewSet();
		FOR i := 0 TO proc.params.len - 1 DO C.Incl(c.allowed, proc.params.Get(i)(T.Param).name) END;
		C.InclKeys(c.allowed, locals); C.InclKeys(c.allowed, consts);
		body := proc.body;
		IF (body.len = 0) OR ~(body.Get(body.len - 1) IS A.Return) OR (body.Get(body.len - 1)(A.Return).value = NIL) THEN
			Fail(c, "helper ", " must end with RETURN expression", proc.line, proc.col); RETURN NIL
		END;
		retExpr := body.Get(body.len - 1)(A.Return).value;
		loops := A.NewList();
		FOR i := 0 TO body.len - 2 DO IF body.Get(i) IS A.While THEN loops.Add(body.Get(i)) END END;
		IF loops.len > 1 THEN
			s := loops.Get(1)(A.Stmt); ShapeErr(" (more than one loop)", s.line, s.col); RETURN NIL
		END;
		c.unassigned := C.NewSet(); C.InclKeys(c.unassigned, locals);
		env := ObvMap.New(); idx := 0;
		WHILE (idx < body.len - 1) & ~(body.Get(idx) IS A.While) DO
			asg := CheckAssign(body.Get(idx)(A.Stmt)); IF ~T.Ok() THEN RETURN NIL END;
			target := asg.target(A.Ident).name;
			env.Put(target^, Subst(c, asg.value, env)); IF ~T.Ok() THEN RETURN NIL END;
			IF c.unassigned.Delete(target^) THEN END;
			INC(idx)
		END;
		Pure(c, retExpr); IF ~T.Ok() THEN RETURN NIL END;
		NEW(h); h.name := proc.name; h.calls := c.calls;
		IF idx = body.len - 1 THEN
			h.derivedBody := Subst(c, retExpr, env); IF ~T.Ok() THEN RETURN NIL END;
			x := ObvStr.NewBuilder(); x.AddStr(c.name); x.Char("(");
			FOR i := 0 TO proc.params.len - 1 DO IF i > 0 THEN x.Add(", ") END; x.AddStr(proc.params.Get(i)(T.Param).name) END;
			x.Add(") = "); Src(h.derivedBody, x); h.derivedText := x.Done();
			RETURN h
		END;
		loop := body.Get(idx)(A.While);
		IF idx # body.len - 2 THEN
			s := body.Get(idx + 1)(A.Stmt); ShapeErr(" (statements after the loop)", s.line, s.col); RETURN NIL
		END;
		IF (loop.loopAnnotation = NIL) OR (loop.loopAnnotation.variant = NIL) THEN
			Fail(c, "helper ", " must terminate: its loop needs a variant annotation '(*@ decreases: V *)' right after 'WHILE ... DO'", loop.line, loop.col);
			RETURN NIL
		END;
		Pure(c, loop.cond); Pure(c, loop.loopAnnotation.variant); IF ~T.Ok() THEN RETURN NIL END;
		loopBody := A.NewList(); i := 0;
		WHILE (i < loop.body.len) & (loop.body.Get(i) IS A.Assert) DO INC(i) END;
		WHILE i < loop.body.len DO loopBody.Add(loop.body.Get(i)); INC(i) END;
		loopVars := A.NewNames();
		FOR i := 0 TO loopBody.len - 1 DO
			asg := CheckAssign(loopBody.Get(i)(A.Stmt)); IF ~T.Ok() THEN RETURN NIL END;
			target := asg.target(A.Ident).name;
			IF loopVars.Index(target^) < 0 THEN loopVars.Add(target) END
		END;
		FOR i := 0 TO loopVars.len - 1 DO
			IF c.unassigned.Has(loopVars.Get(i)^) THEN
				x := ObvStr.NewBuilder(); x.Add("helper "); x.Repr(c.name^); x.Add(": loop variable "); x.Repr(loopVars.Get(i)^);
				x.Add(" must be initialised before the loop"); T.FailB(x, loop.line, loop.col); RETURN NIL
			END
		END;
		loopEnv := ObvMap.New();
		FOR i := 0 TO env.Slots() - 1 DO IF env.At(i, key, v, lx) THEN loopEnv.Put(key^, v) END END;
		FOR i := 0 TO loopVars.len - 1 DO loopEnv.Put(loopVars.Get(i)^, A.NewIdent(loopVars.Get(i), loop.line, loop.col)) END;
		cond := Subst(c, loop.cond, loopEnv); IF ~T.Ok() THEN RETURN NIL END;
		current := ObvMap.New();
		FOR i := 0 TO loopEnv.Slots() - 1 DO IF loopEnv.At(i, key, v, lx) THEN current.Put(key^, v) END END;
		FOR i := 0 TO loopBody.len - 1 DO
			asg := loopBody.Get(i)(A.Assign);
			current.Put(asg.target(A.Ident).name^, Subst(c, asg.value, current)); IF ~T.Ok() THEN RETURN NIL END
		END;
		updates := A.NewList(); init := A.NewList();
		FOR i := 0 TO loopVars.len - 1 DO updates.Add(current.Get(loopVars.Get(i)^)) END;
		result := Subst(c, retExpr, loopEnv); IF ~T.Ok() THEN RETURN NIL END;
		FOR i := 0 TO loopVars.len - 1 DO init.Add(env.Get(loopVars.Get(i)^)) END;
		read := C.NewSet(); FreeIdents(cond, read); FreeIdents(result, read);
		FOR i := 0 TO updates.len - 1 DO FreeIdents(updates.Get(i)(A.Expr), read) END;
		NEW(dl); dl.loopVars := loopVars; dl.loopVarTypes := A.NewList(); dl.init := init; dl.cond := cond;
		dl.updates := updates; dl.result := result; dl.loopParams := A.NewNames();
		FOR i := 0 TO loopVars.len - 1 DO dl.loopVarTypes.Add(locals.Get(loopVars.Get(i)^)(C.VarInfo).type) END;
		FOR i := 0 TO proc.params.len - 1 DO
			prm := proc.params.Get(i)(T.Param); IF read.Has(prm.name^) THEN dl.loopParams.Add(prm.name) END
		END;
		loopName := C.Cat(c.name^, "$loop");
		outer := ObvStr.NewBuilder(); outer.AddStr(c.name); outer.Char("(");
		FOR i := 0 TO proc.params.len - 1 DO IF i > 0 THEN outer.Add(", ") END; outer.AddStr(proc.params.Get(i)(T.Param).name) END;
		outer.Add(") = "); outer.AddStr(loopName); outer.Char("("); first := TRUE;
		FOR i := 0 TO dl.loopParams.len - 1 DO Sep(outer); outer.AddStr(dl.loopParams.Get(i)) END;
		FOR i := 0 TO init.len - 1 DO
			Sep(outer); IF init.Get(i) = NIL THEN outer.Add("None") ELSE Src(init.Get(i)(A.Expr), outer) END
		END;
		outer.Char(")");
		inner := outer; inner.Add("; "); inner.AddStr(loopName); inner.Char("("); first := TRUE;
		FOR i := 0 TO dl.loopParams.len - 1 DO Sep(inner); inner.AddStr(dl.loopParams.Get(i)) END;
		FOR i := 0 TO loopVars.len - 1 DO Sep(inner); inner.AddStr(loopVars.Get(i)) END;
		inner.Add(") = IF "); Src(cond, inner); inner.Add(" THEN "); inner.AddStr(loopName); inner.Char("("); first := TRUE;
		FOR i := 0 TO dl.loopParams.len - 1 DO Sep(inner); inner.AddStr(dl.loopParams.Get(i)) END;
		FOR k := 0 TO updates.len - 1 DO Sep(inner); Src(updates.Get(k)(A.Expr), inner) END;
		inner.Add(") ELSE "); Src(result, inner);
		h.derivedLoop := dl; h.derivedText := inner.Done();
		RETURN h
	END Analyze;

END ObvHelpers.
