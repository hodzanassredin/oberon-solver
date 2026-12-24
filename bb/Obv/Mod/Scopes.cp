MODULE ObvScopes;
(** Вложенные процедуры и обходы AST (scopes.py): подъём на уровень модуля
	с переименованием (rename_expr/rename_type/rename_stmts, lift_procedures),
	обход выражений операторов (visit_stmt_exprs) и исправление вызовов,
	разобранных как охрана типа (calls_misparsed_as_guards). *)

	IMPORT ObvStr, ObvMap, A := ObvAst, T := ObvTypes;

	TYPE
		Str = ObvStr.Str;

		Visitor* = POINTER TO ABSTRACT RECORD END;	(** fn visit_stmt_exprs *)
		Lifted* = POINTER TO RECORD	(** (decl, parent internal name) *)
			decl*: A.ProcDecl;
			parent*: Str	(** NIL: процедура верхнего уровня *)
		END;
		IsProc* = POINTER TO ABSTRACT RECORD END;
		Taken = POINTER TO RECORD m: ObvMap.Map; up: Taken END;	(* занятые имена: слои цепочки объемлющих *)

	VAR counter: INTEGER;

	PROCEDURE (v: Visitor) Visit- (e: A.Expr; isCallee: BOOLEAN), NEW, ABSTRACT;
	(** isCallee: e — callee узла CallExpr или CallStmt (id(e) in callee_ids) *)

	PROCEDURE (p: IsProc) Is- (IN name: ARRAY OF CHAR): BOOLEAN, NEW, ABSTRACT;

	PROCEDURE CopyMap* (m: ObvMap.Map): ObvMap.Map;
		VAR r: ObvMap.Map; i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		r := ObvMap.New();
		IF m # NIL THEN
			FOR i := 0 TO m.Slots() - 1 DO
				IF m.At(i, k, v, x) THEN r.Put(k^, v); r.PutInt(k^, x) END
			END
		END;
		RETURN r
	END CopyMap;

	PROCEDURE Lookup (m: ObvMap.Map; s: Str): Str;
	(* m.get(s, s) *)
		VAR v: ANYPTR;
	BEGIN
		IF (s = NIL) OR (m = NIL) THEN RETURN s END;
		v := m.Get(s^);
		IF v # NIL THEN RETURN v(T.Name).s END;
		RETURN s
	END Lookup;

	(* --- переименование ------------------------------------------------- *)

	PROCEDURE RenameExpr* (e: A.Expr; m: ObvMap.Map);
		VAR i, k: INTEGER; inner: ObvMap.Map; se: A.SetElem; key: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.Ident DO e.name := Lookup(m, e.name)
		| e: A.Field DO RenameExpr(e.base, m)
		| e: A.Deref DO RenameExpr(e.base, m)
		| e: A.TypeGuard DO RenameExpr(e.base, m); e.typeName := Lookup(m, e.typeName)
		| e: A.Index DO RenameExpr(e.base, m); RenameExpr(e.index, m)
		| e: A.CallExpr DO
			RenameExpr(e.callee, m);
			FOR i := 0 TO e.args.len - 1 DO RenameExpr(e.args.Get(i)(A.Expr), m) END
		| e: A.BinOp DO RenameExpr(e.left, m); RenameExpr(e.right, m)
		| e: A.UnOp DO RenameExpr(e.operand, m)
		| e: A.OldExpr DO RenameExpr(e.inner, m)
		| e: A.QuantExpr DO
			inner := ObvMap.New();
			FOR k := 0 TO m.Slots() - 1 DO
				IF m.At(k, key, v, x) & (e.vars.Index(key^) < 0) THEN inner.Put(key^, v) END
			END;
			RenameExpr(e.domain, inner); RenameExpr(e.body, inner)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); RenameExpr(se.first, m); RenameExpr(se.last, m)
			END
		ELSE
		END
	END RenameExpr;

	PROCEDURE RenameType* (t: A.TypeExpr; m: ObvMap.Map);
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		IF t = NIL THEN RETURN END;
		WITH t: A.NamedType DO t.name := Lookup(m, t.name)
		| t: A.ArrayType DO
			FOR i := 0 TO t.lengths.len - 1 DO
				x := t.lengths.Get(i); IF x # NIL THEN RenameExpr(x(A.Expr), m) END
			END;
			RenameType(t.elem, m)
		| t: A.RecordType DO
			IF t.base # NIL THEN t.base := Lookup(m, t.base) END;
			FOR i := 0 TO t.fields.len - 1 DO RenameType(t.fields.Get(i)(A.FieldDecl).type, m) END
		| t: A.PointerType DO RenameType(t.target, m)
		ELSE
		END
	END RenameType;

	PROCEDURE RenameStmts* (l: A.List; m: ObvMap.Map);
		VAR i, j, k: INTEGER; s: A.Stmt; br: A.IfBranch; cb: A.CaseBranch; lab: A.CaseLabel;

		PROCEDURE Ann (ann: A.LoopAnnotation);
			VAR q: INTEGER;
		BEGIN
			IF ann # NIL THEN
				RenameExpr(ann.variant, m);
				FOR q := 0 TO ann.invariants.len - 1 DO RenameExpr(ann.invariants.Get(q)(A.Expr), m) END
			END
		END Ann;

	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i)(A.Stmt);
			WITH s: A.Assign DO RenameExpr(s.target, m); RenameExpr(s.value, m)
			| s: A.CallStmt DO
				RenameExpr(s.callee, m);
				FOR j := 0 TO s.args.len - 1 DO RenameExpr(s.args.Get(j)(A.Expr), m) END
			| s: A.Assert DO RenameExpr(s.cond, m)
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO
					br := s.branches.Get(j)(A.IfBranch); RenameExpr(br.cond, m); RenameStmts(br.body, m)
				END;
				RenameStmts(s.elseBody, m)
			| s: A.While DO RenameExpr(s.cond, m); RenameStmts(s.body, m); Ann(s.loopAnnotation)
			| s: A.Repeat DO RenameExpr(s.cond, m); RenameStmts(s.body, m); Ann(s.loopAnnotation)
			| s: A.Case DO
				RenameExpr(s.expr, m);
				FOR j := 0 TO s.branches.len - 1 DO
					cb := s.branches.Get(j)(A.CaseBranch);
					FOR k := 0 TO cb.labels.len - 1 DO
						lab := cb.labels.Get(k)(A.CaseLabel); RenameExpr(lab.start, m); RenameExpr(lab.end, m)
					END;
					RenameStmts(cb.body, m)
				END;
				RenameStmts(s.elseBody, m)
			| s: A.For DO
				RenameExpr(s.var, m); RenameExpr(s.start, m); RenameExpr(s.end, m); RenameExpr(s.step, m);
				RenameStmts(s.body, m); Ann(s.loopAnnotation)
			| s: A.Return DO RenameExpr(s.value, m)
			ELSE
			END
		END
	END RenameStmts;

	(* --- подъём вложенных процедур ------------------------------------- *)

	PROCEDURE (t: Taken) Has (IN name: ARRAY OF CHAR): BOOLEAN, NEW;
		VAR q: Taken;
	BEGIN
		q := t;
		WHILE q # NIL DO IF q.m.Has(name) THEN RETURN TRUE END; q := q.up END;
		RETURN FALSE
	END Has;

	PROCEDURE NewTaken (up: Taken; m: ObvMap.Map): Taken;
		VAR t: Taken;
	BEGIN
		NEW(t); t.up := up; t.m := m; RETURN t
	END NewTaken;

	PROCEDURE Fresh (IN name: ARRAY OF CHAR; taken: Taken): Str;
		VAR b: ObvStr.Builder; c: Str;
	BEGIN
		REPEAT
			INC(counter);
			b := ObvStr.NewBuilder(); b.Add(name); b.Char("$"); b.Int(counter); c := b.Done()
		UNTIL ~taken.Has(c^);
		RETURN c
	END Fresh;

	PROCEDURE Lift (pd: A.ProcDecl; internal: Str; outerMap: ObvMap.Map; taken: Taken; parent: Str; out: A.List);
		VAR localMap, ownMap, rm: ObvMap.Map; chainTaken: Taken; own: A.Names; i: INTEGER; name, new: Str;
			nested: A.List; n: A.ProcDecl; b: ObvStr.Builder; lf: Lifted;
			key: ObvMap.Key; v: ANYPTR; x: LONGINT;
			prm: A.Param; cd: A.ConstDecl; td: A.TypeDecl; vd: A.VarDecl;
	BEGIN
		localMap := CopyMap(outerMap);
		own := A.NewNames();
		FOR i := 0 TO pd.params.len - 1 DO own.Add(pd.params.Get(i)(A.Param).name) END;
		FOR i := 0 TO pd.consts.len - 1 DO own.Add(pd.consts.Get(i)(A.ConstDecl).name) END;
		FOR i := 0 TO pd.types.len - 1 DO own.Add(pd.types.Get(i)(A.TypeDecl).name) END;
		FOR i := 0 TO pd.vars.len - 1 DO own.Add(pd.vars.Get(i)(A.VarDecl).name) END;
		chainTaken := NewTaken(taken, ObvMap.New());	(* слой поверх объемлющих: копия имён модуля на каждую процедуру — n² (CtlExcel9) *)
		ownMap := ObvMap.New();
		FOR i := 0 TO own.len - 1 DO
			name := own.Get(i);
			IF ~ownMap.Has(name^) THEN
				IF chainTaken.Has(name^) THEN new := Fresh(name^, chainTaken) ELSE new := name END;
				ownMap.Put(name^, T.Box(new)); chainTaken.m.Put(new^, NIL)
			END
		END;
		FOR i := 0 TO ownMap.Slots() - 1 DO
			IF ownMap.At(i, key, v, x) THEN localMap.Put(key^, v) END
		END;
		FOR i := 0 TO pd.nested.len - 1 DO
			n := pd.nested.Get(i)(A.ProcDecl);
			b := ObvStr.NewBuilder(); b.AddStr(internal); b.Char("."); b.AddStr(n.name);
			localMap.Put(n.name^, T.Box(b.Done()))
		END;
		FOR i := 0 TO pd.params.len - 1 DO RenameType(pd.params.Get(i)(A.Param).type, outerMap) END;
		FOR i := 0 TO pd.params.len - 1 DO prm := pd.params.Get(i)(A.Param); prm.name := Lookup(ownMap, prm.name) END;
		IF pd.returnType # NIL THEN RenameType(pd.returnType, outerMap) END;
		FOR i := 0 TO pd.consts.len - 1 DO
			cd := pd.consts.Get(i)(A.ConstDecl); RenameExpr(cd.expr, localMap); cd.name := Lookup(ownMap, cd.name)
		END;
		FOR i := 0 TO pd.types.len - 1 DO
			td := pd.types.Get(i)(A.TypeDecl); RenameType(td.type, localMap); td.name := Lookup(ownMap, td.name)
		END;
		FOR i := 0 TO pd.vars.len - 1 DO
			vd := pd.vars.Get(i)(A.VarDecl); RenameType(vd.type, localMap); vd.name := Lookup(ownMap, vd.name)
		END;
		RenameStmts(pd.body, localMap);
		nested := pd.nested; pd.nested := A.NewList();
		pd.sourceName := pd.name; pd.name := internal;
		rm := ObvMap.New();
		FOR i := 0 TO localMap.Slots() - 1 DO
			IF localMap.At(i, key, v, x) & (v(T.Name).s^ # key^) THEN rm.Put(key^, v) END
		END;
		pd.renameMap := rm;
		NEW(lf); lf.decl := pd; lf.parent := parent; out.Add(lf);
		FOR i := 0 TO nested.len - 1 DO
			n := nested.Get(i)(A.ProcDecl);
			Lift(n, localMap.Get(n.name^)(T.Name).s, localMap, chainTaken, internal, out)
		END
	END Lift;

	PROCEDURE LiftProcedures* (procs: A.List; moduleNames: ObvMap.Map): A.List;
	(** lift_procedures: список Lifted, родитель раньше вложенных. *)
		VAR out: A.List; i: INTEGER; pd: A.ProcDecl;
	BEGIN
		out := A.NewList(); counter := 0;
		FOR i := 0 TO procs.len - 1 DO
			pd := procs.Get(i)(A.ProcDecl);
			Lift(pd, pd.name, ObvMap.New(), NewTaken(NIL, moduleNames), NIL, out)
		END;
		RETURN out
	END LiftProcedures;

	(* --- обход выражений ------------------------------------------------ *)

	PROCEDURE VisitExpr* (e: A.Expr; v: Visitor; isCallee: BOOLEAN);
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.Field DO VisitExpr(e.base, v, FALSE)
		| e: A.Deref DO VisitExpr(e.base, v, FALSE)
		| e: A.TypeGuard DO VisitExpr(e.base, v, FALSE)
		| e: A.Index DO VisitExpr(e.base, v, FALSE); VisitExpr(e.index, v, FALSE)
		| e: A.CallExpr DO
			VisitExpr(e.callee, v, TRUE);
			FOR i := 0 TO e.args.len - 1 DO VisitExpr(e.args.Get(i)(A.Expr), v, FALSE) END
		| e: A.BinOp DO VisitExpr(e.left, v, FALSE); VisitExpr(e.right, v, FALSE)
		| e: A.UnOp DO VisitExpr(e.operand, v, FALSE)
		| e: A.OldExpr DO VisitExpr(e.inner, v, FALSE)
		| e: A.QuantExpr DO VisitExpr(e.domain, v, FALSE); VisitExpr(e.body, v, FALSE)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); VisitExpr(se.first, v, FALSE); VisitExpr(se.last, v, FALSE)
			END
		ELSE
		END;
		v.Visit(e, isCallee)
	END VisitExpr;

	PROCEDURE VisitStmtExprs* (l: A.List; v: Visitor);
	(** visit_stmt_exprs: каждое выражение операторов l, дети раньше. *)
		VAR i, j: INTEGER; s: A.Stmt; br: A.IfBranch;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i)(A.Stmt);
			WITH s: A.Assign DO VisitExpr(s.target, v, FALSE); VisitExpr(s.value, v, FALSE)
			| s: A.CallStmt DO
				VisitExpr(s.callee, v, TRUE);
				FOR j := 0 TO s.args.len - 1 DO VisitExpr(s.args.Get(j)(A.Expr), v, FALSE) END
			| s: A.Assert DO VisitExpr(s.cond, v, FALSE)
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO
					br := s.branches.Get(j)(A.IfBranch); VisitExpr(br.cond, v, FALSE); VisitStmtExprs(br.body, v)
				END;
				VisitStmtExprs(s.elseBody, v)
			| s: A.While DO VisitExpr(s.cond, v, FALSE); VisitStmtExprs(s.body, v)
			| s: A.Repeat DO VisitExpr(s.cond, v, FALSE); VisitStmtExprs(s.body, v)
			| s: A.Case DO
				VisitExpr(s.expr, v, FALSE);
				FOR j := 0 TO s.branches.len - 1 DO VisitStmtExprs(s.branches.Get(j)(A.CaseBranch).body, v) END;
				VisitStmtExprs(s.elseBody, v)
			| s: A.For DO
				VisitExpr(s.start, v, FALSE); VisitExpr(s.end, v, FALSE); VisitExpr(s.step, v, FALSE);
				VisitStmtExprs(s.body, v)
			| s: A.Return DO VisitExpr(s.value, v, FALSE)
			ELSE
			END
		END
	END VisitStmtExprs;

	(* --- F(x).f: вызов, а не охрана типа -------------------------------- *)

	PROCEDURE Fix (e: A.Expr; p: IsProc): A.Expr;
		VAR i: INTEGER; se: A.SetElem; c: A.CallExpr;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Field DO e.base := Fix(e.base, p)
		| e: A.Deref DO e.base := Fix(e.base, p)
		| e: A.TypeGuard DO
			e.base := Fix(e.base, p);
			IF (e.base IS A.Ident) & p.Is(e.base(A.Ident).name^) THEN
				NEW(c); c.callee := e.base; c.args := A.NewList();
				c.args.Add(A.NewIdent(e.typeName, e.line, e.col));
				c.line := e.base.line; c.col := e.base.col;
				RETURN c
			END
		| e: A.Index DO e.base := Fix(e.base, p); e.index := Fix(e.index, p)
		| e: A.CallExpr DO
			e.callee := Fix(e.callee, p);
			FOR i := 0 TO e.args.len - 1 DO e.args.Set(i, Fix(e.args.Get(i)(A.Expr), p)) END
		| e: A.BinOp DO e.left := Fix(e.left, p); e.right := Fix(e.right, p)
		| e: A.UnOp DO e.operand := Fix(e.operand, p)
		| e: A.OldExpr DO e.inner := Fix(e.inner, p)
		| e: A.QuantExpr DO e.domain := Fix(e.domain, p); e.body := Fix(e.body, p)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); se.first := Fix(se.first, p); se.last := Fix(se.last, p)
			END
		ELSE
		END;
		RETURN e
	END Fix;

	PROCEDURE CallsMisparsedAsGuards* (l: A.List; p: IsProc);
		VAR i, j: INTEGER; s: A.Stmt; br: A.IfBranch;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i)(A.Stmt);
			WITH s: A.Assign DO s.target := Fix(s.target, p); s.value := Fix(s.value, p)
			| s: A.CallStmt DO
				s.callee := Fix(s.callee, p);
				FOR j := 0 TO s.args.len - 1 DO s.args.Set(j, Fix(s.args.Get(j)(A.Expr), p)) END
			| s: A.Assert DO s.cond := Fix(s.cond, p)
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO
					br := s.branches.Get(j)(A.IfBranch); br.cond := Fix(br.cond, p); CallsMisparsedAsGuards(br.body, p)
				END;
				CallsMisparsedAsGuards(s.elseBody, p)
			| s: A.While DO s.cond := Fix(s.cond, p); CallsMisparsedAsGuards(s.body, p)
			| s: A.Repeat DO s.cond := Fix(s.cond, p); CallsMisparsedAsGuards(s.body, p)
			| s: A.Case DO
				s.expr := Fix(s.expr, p);
				FOR j := 0 TO s.branches.len - 1 DO CallsMisparsedAsGuards(s.branches.Get(j)(A.CaseBranch).body, p) END;
				CallsMisparsedAsGuards(s.elseBody, p)
			| s: A.For DO
				s.start := Fix(s.start, p); s.end := Fix(s.end, p); s.step := Fix(s.step, p);
				CallsMisparsedAsGuards(s.body, p)
			| s: A.Return DO s.value := Fix(s.value, p)
			ELSE
			END
		END
	END CallsMisparsedAsGuards;

	(* --- все операторы (_iter_stmts) ----------------------------------- *)

	PROCEDURE IterStmts* (l: A.List; out: A.List);
	(** _iter_stmts: операторы l и вложенные, в порядке обхода. *)
		VAR i, j: INTEGER; s: A.Stmt;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i)(A.Stmt); out.Add(s);
			WITH s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO IterStmts(s.branches.Get(j)(A.IfBranch).body, out) END;
				IterStmts(s.elseBody, out)
			| s: A.While DO IterStmts(s.body, out)
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO IterStmts(s.branches.Get(j)(A.CaseBranch).body, out) END;
				IterStmts(s.elseBody, out)
			| s: A.For DO IterStmts(s.body, out)
			| s: A.Repeat DO IterStmts(s.body, out)
			ELSE
			END
		END
	END IterStmts;

	PROCEDURE AllStmts* (l: A.List): A.List;
		VAR out: A.List;
	BEGIN
		out := A.NewList(); IterStmts(l, out);
		RETURN out
	END AllStmts;

END ObvScopes.
