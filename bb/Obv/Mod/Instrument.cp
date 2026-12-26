MODULE ObvInstrument;
(** Препроцессор контрактов в ASSERT времени выполнения (instrument.py,
	instrument_cli.py): requires — ASSERT(cond) (*@ requires #i *) в начале
	тела, ensures — ASSERT(cond) (*@ ensures #i *) перед единственным
	RETURN функции или в конце собственной процедуры; операнды old
	снимаются в свежие локальные rtOldN при входе, result — локальная
	rtResultN. Модуль меняется на месте после семантики (Python работает с
	deepcopy того же разобранного и проанализированного модуля), печать —
	ObvPrinter. Первая ошибка — ObvTypes.err, как первое исключение Python.
		ObvInstrument.Run IN OUT
	пишет в OUT текст или строку «L:C: error: msg» / «error: msg»; статус
	ObvRun: 0 — готово, 1 — ошибка, 2 — файл не прочитан или неверные
	параметры. *)

	IMPORT DevCommanders, TextModels, ObvBuf, ObvStr, ObvMap, ObvErrors, A := ObvAst, T := ObvTypes, C := ObvSemCore,
		ObvJsonIo, ObvO7Parse, ObvPrinter, ObvRun, ObvStubs, ObvSema;

	CONST
		kOld = 0; kResult = 1;
		maxExpandedArray = 256;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;
		Builder = ObvStr.Builder;

		Inference = POINTER TO RECORD
			m: ObvSema.ModuleInfo;
			p: C.ProcInfo;
			names: A.Names	(** sorted(dict(module.types) | proc.types) *)
		END;

		EnsureCode = POINTER TO RECORD
			expr: A.Expr; line, col: INTEGER; tag: Str
		END;

		OldInfo = POINTER TO RECORD
			name: Str; inner: A.Expr; line, col: INTEGER
		END;

		GenCtx = RECORD
			used, env, spec: Map;
			vars: A.List;
			where: Str
		END;

		Ctx = RECORD
			ensures: A.List;	(** EnsureCode *)
			resultName: Str;
			needsResult, isFunction: BOOLEAN;
			fname: Str
		END;

	VAR
		genSeen: Map;	(** имена спецфункций, уже поставленных в genOrder *)
		genOrder: A.List;	(** C.SpecFunction: процедуры для вставки, зависимости раньше *)
		genNames: Map;	(** имя спецфункции -> T.Name: имя сгенерированной процедуры rt<Имя> *)
		genTaken: Map;
		needCount, needPerm: BOOLEAN;	(** контракт вызывает COUNT/PERM: вставить rtCount/rtPerm (TASK.md 10.11) *)

	(* --- ошибки и конструкторы ---------------------------------------- *)

	PROCEDURE Ok (): BOOLEAN;
	BEGIN
		RETURN T.Ok()
	END Ok;

	PROCEDURE Fail (IN msg: ARRAY OF CHAR; line, col: INTEGER);
	BEGIN
		T.Fail(ObvStr.New(msg), line, col)
	END Fail;

	PROCEDURE NewInt (v: LONGINT; line, col: INTEGER): A.IntLit;
		VAR x: A.IntLit;
	BEGIN
		NEW(x); x.value := v; A.SetPos(x, line, col);
		RETURN x
	END NewInt;

	PROCEDURE NewBool (v: BOOLEAN; line, col: INTEGER): A.BoolLit;
		VAR x: A.BoolLit;
	BEGIN
		NEW(x); x.value := v; A.SetPos(x, line, col);
		RETURN x
	END NewBool;

	PROCEDURE NewField (base: A.Expr; name: Str; line, col: INTEGER): A.Field;
		VAR x: A.Field;
	BEGIN
		NEW(x); x.base := base; x.name := name; A.SetPos(x, line, col);
		RETURN x
	END NewField;

	PROCEDURE NewIndex (base, index: A.Expr; line, col: INTEGER): A.Index;
		VAR x: A.Index;
	BEGIN
		NEW(x); x.base := base; x.index := index; A.SetPos(x, line, col);
		RETURN x
	END NewIndex;

	PROCEDURE NewCall (callee: A.Expr; args: A.List; line, col: INTEGER): A.CallExpr;
		VAR x: A.CallExpr;
	BEGIN
		NEW(x); x.callee := callee; x.args := args; A.SetPos(x, line, col);
		RETURN x
	END NewCall;

	PROCEDURE NewAssert (cond: A.Expr; tag: Str; line, col: INTEGER): A.Assert;
		VAR s: A.Assert;
	BEGIN
		NEW(s); s.cond := cond; s.trap := NIL; s.tag := tag; s.ghost := FALSE; A.SetPos(s, line, col);
		RETURN s
	END NewAssert;

	PROCEDURE NewAssign (target, value: A.Expr; line, col: INTEGER): A.Assign;
		VAR s: A.Assign;
	BEGIN
		NEW(s); s.target := target; s.value := value; A.SetPos(s, line, col);
		RETURN s
	END NewAssign;

	PROCEDURE NewNamed (name: Str; line, col: INTEGER): A.NamedType;
		VAR t: A.NamedType;
	BEGIN
		NEW(t); t.name := name; A.SetPos(t, line, col);
		RETURN t
	END NewNamed;

	PROCEDURE Insert (l: A.List; idx: INTEGER; x: ANYPTR);
		VAR i: INTEGER;
	BEGIN
		l.Add(NIL);
		FOR i := l.len - 1 TO idx + 1 BY -1 DO l.Set(i, l.Get(i - 1)) END;
		l.Set(idx, x)
	END Insert;

	(* --- repr узлов (dataclass __repr__ Python) -------------------------- *)

	PROCEDURE Pos (b: Builder; n: A.Node);
	BEGIN
		b.Add("pos=Pos(line="); b.Int(n.line); b.Add(", col="); b.Int(n.col); b.Add("))")
	END Pos;

	PROCEDURE Repr (e: A.Expr; b: Builder);
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN b.Add("None"); RETURN END;
		WITH e: A.IntLit DO b.Add("IntLit(value="); b.Int(e.value); b.Add(", ")
		| e: A.BoolLit DO b.Add("BoolLit(value="); IF e.value THEN b.Add("True") ELSE b.Add("False") END; b.Add(", ")
		| e: A.CharLit DO b.Add("CharLit(value="); b.Int(e.value); b.Add(", ")
		| e: A.StrLit DO b.Add("StrLit(value="); b.Repr(e.value^); b.Add(", ")
		| e: A.RealLit DO b.Add("RealLit(text="); b.Repr(e.text^); b.Add(", ")
		| e: A.NilLit DO b.Add("NilLit(")
		| e: A.SetLit DO
			b.Add("SetLit(elements=[");
			FOR i := 0 TO e.elements.len - 1 DO
				IF i > 0 THEN b.Add(", ") END;
				se := e.elements.Get(i)(A.SetElem);
				b.Char("("); Repr(se.first, b); b.Add(", "); Repr(se.last, b); b.Char(")")
			END;
			b.Add("], ")
		| e: A.Deref DO b.Add("Deref(base="); Repr(e.base, b); b.Add(", ")
		| e: A.TypeGuard DO b.Add("TypeGuard(base="); Repr(e.base, b); b.Add(", type_name="); b.Repr(e.typeName^); b.Add(", ")
		| e: A.Ident DO b.Add("Ident(name="); b.Repr(e.name^); b.Add(", ")
		| e: A.Field DO b.Add("Field(base="); Repr(e.base, b); b.Add(", name="); b.Repr(e.name^); b.Add(", ")
		| e: A.Index DO b.Add("Index(base="); Repr(e.base, b); b.Add(", index="); Repr(e.index, b); b.Add(", ")
		| e: A.CallExpr DO
			b.Add("CallExpr(callee="); Repr(e.callee, b); b.Add(", args=[");
			FOR i := 0 TO e.args.len - 1 DO IF i > 0 THEN b.Add(", ") END; Repr(e.args.Get(i)(A.Expr), b) END;
			b.Add("], ")
		| e: A.BinOp DO
			b.Add("BinOp(op="); b.Repr(e.op^); b.Add(", left="); Repr(e.left, b); b.Add(", right="); Repr(e.right, b); b.Add(", ")
		| e: A.UnOp DO b.Add("UnOp(op="); b.Repr(e.op^); b.Add(", operand="); Repr(e.operand, b); b.Add(", ")
		| e: A.OldExpr DO b.Add("OldExpr(inner="); Repr(e.inner, b); b.Add(", ")
		| e: A.QuantExpr DO
			b.Add("QuantExpr(kind="); b.Repr(e.kind^); b.Add(", vars=(");
			FOR i := 0 TO e.vars.len - 1 DO IF i > 0 THEN b.Add(", ") END; b.Repr(e.vars.Get(i)^) END;
			IF e.vars.len = 1 THEN b.Char(",") END;
			b.Add("), domain="); Repr(e.domain, b); b.Add(", body="); Repr(e.body, b); b.Add(", ")
		| e: A.ResultExpr DO b.Add("ResultExpr(")
		ELSE b.Add("Expr(")
		END;
		Pos(b, e)
	END Repr;

	PROCEDURE FailExpr (IN pre: ARRAY OF CHAR; e: A.Expr; IN post: ARRAY OF CHAR);
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(pre); Repr(e, b); b.Add(post);
		T.FailB(b, e.line, e.col)
	END FailExpr;

	(* --- обход выражений ------------------------------------------------ *)

	PROCEDURE Contains (e: A.Expr; k: INTEGER): BOOLEAN;
	(* _contains(expr, OldExpr | ResultExpr) по _walk_expr *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		IF (k = kOld) & (e IS A.OldExpr) OR (k = kResult) & (e IS A.ResultExpr) THEN RETURN TRUE END;
		WITH e: A.OldExpr DO RETURN Contains(e.inner, k)
		| e: A.QuantExpr DO RETURN Contains(e.domain, k) OR Contains(e.body, k)
		| e: A.Field DO RETURN Contains(e.base, k)
		| e: A.Index DO RETURN Contains(e.base, k) OR Contains(e.index, k)
		| e: A.CallExpr DO
			IF Contains(e.callee, k) THEN RETURN TRUE END;
			FOR i := 0 TO e.args.len - 1 DO IF Contains(e.args.Get(i)(A.Expr), k) THEN RETURN TRUE END END;
			RETURN FALSE
		| e: A.BinOp DO RETURN Contains(e.left, k) OR Contains(e.right, k)
		| e: A.UnOp DO RETURN Contains(e.operand, k)
		ELSE RETURN FALSE
		END
	END Contains;

	PROCEDURE UsesSpec (e: A.Expr; spec: Map): BOOLEAN;
	(* _uses_spec_features *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.QuantExpr DO RETURN TRUE
		| e: A.OldExpr DO RETURN UsesSpec(e.inner, spec)
		| e: A.Field DO RETURN UsesSpec(e.base, spec)
		| e: A.Index DO RETURN UsesSpec(e.base, spec) OR UsesSpec(e.index, spec)
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) & spec.Has(e.callee(A.Ident).name^) THEN RETURN TRUE END;
			IF UsesSpec(e.callee, spec) THEN RETURN TRUE END;
			FOR i := 0 TO e.args.len - 1 DO IF UsesSpec(e.args.Get(i)(A.Expr), spec) THEN RETURN TRUE END END;
			RETURN FALSE
		| e: A.BinOp DO RETURN UsesSpec(e.left, spec) OR UsesSpec(e.right, spec)
		| e: A.UnOp DO RETURN UsesSpec(e.operand, spec)
		ELSE RETURN FALSE
		END
	END UsesSpec;

	PROCEDURE^ StmtsUseSpec (l: A.List; spec: Map): BOOLEAN;

	PROCEDURE StmtUsesSpec (s: A.Stmt; spec: Map): BOOLEAN;
	(* _stmt_uses_spec_features *)
		VAR i, j: INTEGER; br: A.IfBranch; cb: A.CaseBranch; lab: A.CaseLabel;
	BEGIN
		WITH s: A.Assign DO RETURN UsesSpec(s.target, spec) OR UsesSpec(s.value, spec)
		| s: A.CallStmt DO
			IF UsesSpec(s.callee, spec) THEN RETURN TRUE END;
			FOR i := 0 TO s.args.len - 1 DO IF UsesSpec(s.args.Get(i)(A.Expr), spec) THEN RETURN TRUE END END;
			RETURN FALSE
		| s: A.Assert DO RETURN UsesSpec(s.cond, spec) OR UsesSpec(s.trap, spec)
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch);
				IF UsesSpec(br.cond, spec) OR StmtsUseSpec(br.body, spec) THEN RETURN TRUE END
			END;
			RETURN StmtsUseSpec(s.elseBody, spec)
		| s: A.While DO RETURN UsesSpec(s.cond, spec) OR StmtsUseSpec(s.body, spec)
		| s: A.Case DO
			IF UsesSpec(s.expr, spec) THEN RETURN TRUE END;
			FOR i := 0 TO s.branches.len - 1 DO
				cb := s.branches.Get(i)(A.CaseBranch);
				FOR j := 0 TO cb.labels.len - 1 DO
					lab := cb.labels.Get(j)(A.CaseLabel);
					IF UsesSpec(lab.start, spec) OR UsesSpec(lab.end, spec) THEN RETURN TRUE END
				END;
				IF StmtsUseSpec(cb.body, spec) THEN RETURN TRUE END
			END;
			RETURN StmtsUseSpec(s.elseBody, spec)
		| s: A.For DO
			RETURN UsesSpec(s.start, spec) OR UsesSpec(s.end, spec) OR UsesSpec(s.step, spec) OR StmtsUseSpec(s.body, spec)
		| s: A.Repeat DO RETURN UsesSpec(s.cond, spec) OR StmtsUseSpec(s.body, spec)
		| s: A.Return DO RETURN UsesSpec(s.value, spec)
		ELSE RETURN FALSE
		END
	END StmtUsesSpec;

	PROCEDURE StmtsUseSpec (l: A.List; spec: Map): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN FALSE END;
		FOR i := 0 TO l.len - 1 DO IF StmtUsesSpec(l.Get(i)(A.Stmt), spec) THEN RETURN TRUE END END;
		RETURN FALSE
	END StmtsUseSpec;

	PROCEDURE OuterOld (e: A.Expr; out: A.List);
	(* _outer_old_nodes *)
		VAR i: INTEGER;
	BEGIN
		WITH e: A.OldExpr DO out.Add(e)
		| e: A.Field DO OuterOld(e.base, out)
		| e: A.Index DO OuterOld(e.base, out); OuterOld(e.index, out)
		| e: A.CallExpr DO
			OuterOld(e.callee, out);
			FOR i := 0 TO e.args.len - 1 DO OuterOld(e.args.Get(i)(A.Expr), out) END
		| e: A.BinOp DO OuterOld(e.left, out); OuterOld(e.right, out)
		| e: A.UnOp DO OuterOld(e.operand, out)
		ELSE
		END
	END OuterOld;

	PROCEDURE Key (e: A.Expr; b: Builder);
	(* _expr_key: структурный ключ без позиций *)
		VAR i: INTEGER;
	BEGIN
		IF ~Ok() THEN RETURN END;
		WITH e: A.IntLit DO b.Add("(int "); b.Int(e.value); b.Char(")")
		| e: A.BoolLit DO IF e.value THEN b.Add("(bool T)") ELSE b.Add("(bool F)") END
		| e: A.Ident DO b.Add("(id "); b.AddStr(e.name); b.Char(")")
		| e: A.Field DO b.Add("(field "); Key(e.base, b); b.Char(" "); b.AddStr(e.name); b.Char(")")
		| e: A.Index DO b.Add("(index "); Key(e.base, b); b.Char(" "); Key(e.index, b); b.Char(")")
		| e: A.CallExpr DO
			b.Add("(call "); Key(e.callee, b); b.Add(" (");
			FOR i := 0 TO e.args.len - 1 DO b.Char(" "); Key(e.args.Get(i)(A.Expr), b) END;
			b.Add("))")
		| e: A.BinOp DO b.Add("(bin "); b.AddStr(e.op); b.Char(" "); Key(e.left, b); b.Char(" "); Key(e.right, b); b.Char(")")
		| e: A.UnOp DO b.Add("(un "); b.AddStr(e.op); b.Char(" "); Key(e.operand, b); b.Char(")")
		| e: A.OldExpr DO b.Add("(old "); Key(e.inner, b); b.Char(")")
		| e: A.ResultExpr DO b.Add("(result)")
		| e: A.QuantExpr DO
			b.Add("(quant "); b.AddStr(e.kind); b.Add(" (");
			FOR i := 0 TO e.vars.len - 1 DO b.Char(" "); b.AddStr(e.vars.Get(i)) END;
			b.Add(") "); Key(e.domain, b); b.Char(" "); Key(e.body, b); b.Char(")")
		ELSE FailExpr("cannot key expression ", e, "")	(* TypeError Python *)
		END
	END Key;

	PROCEDURE KeyOf (e: A.Expr): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); Key(e, b);
		RETURN b.Done()
	END KeyOf;

	PROCEDURE Flatten (e: A.Expr): A.Expr;
	(* _flatten_old: вложенные old — значения при входе *)
		VAR i: INTEGER; args: A.List; q: A.QuantExpr;
	BEGIN
		IF ~Ok() THEN RETURN e END;
		WITH e: A.OldExpr DO RETURN Flatten(e.inner)
		| e: A.IntLit DO RETURN e
		| e: A.BoolLit DO RETURN e
		| e: A.Ident DO RETURN e
		| e: A.ResultExpr DO RETURN e
		| e: A.Field DO RETURN NewField(Flatten(e.base), e.name, e.line, e.col)
		| e: A.Index DO RETURN NewIndex(Flatten(e.base), Flatten(e.index), e.line, e.col)
		| e: A.CallExpr DO
			args := A.NewList();
			FOR i := 0 TO e.args.len - 1 DO args.Add(Flatten(e.args.Get(i)(A.Expr))) END;
			RETURN NewCall(Flatten(e.callee), args, e.line, e.col)
		| e: A.BinOp DO RETURN A.NewBinOp(e.op, Flatten(e.left), Flatten(e.right), e.line, e.col)
		| e: A.UnOp DO RETURN A.NewUnOp(e.op, Flatten(e.operand), e.line, e.col)
		| e: A.QuantExpr DO
			NEW(q); q.kind := e.kind; q.vars := e.vars; q.domain := Flatten(e.domain); q.body := Flatten(e.body);
			A.SetPos(q, e.line, e.col);
			RETURN q
		ELSE FailExpr("cannot flatten expression ", e, ""); RETURN e	(* TypeError Python *)
		END
	END Flatten;

	(* --- вывод типов выражений контракта (_TypeInference) --------------- *)

	PROCEDURE NewInference (m: ObvSema.ModuleInfo; p: C.ProcInfo): Inference;
		VAR inf: Inference; s: Map;
	BEGIN
		NEW(inf); inf.m := m; inf.p := p;
		s := C.NewSet(); C.InclKeys(s, m.types); C.InclKeys(s, p.types);
		inf.names := C.SortedKeys(s);
		RETURN inf
	END NewInference;

	PROCEDURE (inf: Inference) TypeOf (IN name: ARRAY OF CHAR): T.Type, NEW;
	BEGIN
		IF inf.p.types.Has(name) THEN RETURN inf.p.types.Get(name)(T.Type) END;
		RETURN inf.m.types.Get(name)(T.Type)
	END TypeOf;

	PROCEDURE (inf: Inference) NameOf (t: T.Type): Str, NEW;
	(* первое имя в sorted(types) с types[name] is t *)
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO inf.names.len - 1 DO
			IF inf.TypeOf(inf.names.Get(i)^) = t THEN RETURN inf.names.Get(i) END
		END;
		RETURN NIL
	END NameOf;

	PROCEDURE (inf: Inference) ResolveTypeName (e: A.Expr; name: Str): T.Type, NEW;
		VAR b: Builder;
	BEGIN
		IF name^ = "INTEGER" THEN RETURN T.intT END;
		IF name^ = "BOOLEAN" THEN RETURN T.boolT END;
		IF (name^ = "ADDRESS") OR (name^ = "BYTE") THEN RETURN T.intT END;
		IF inf.p.types.Has(name^) THEN RETURN inf.p.types.Get(name^)(T.Type) END;
		IF inf.m.types.Has(name^) THEN RETURN inf.m.types.Get(name^)(T.Type) END;
		b := ObvStr.NewBuilder(); b.Add("unknown type name "); b.Repr(name^); b.Add(" in contract expression");
		T.FailB(b, e.line, e.col);
		RETURN NIL
	END ResolveTypeName;

	PROCEDURE FailOp (IN pre: ARRAY OF CHAR; op: Str; IN post: ARRAY OF CHAR; e: A.Expr);
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(pre); b.Repr(op^); b.Add(post);
		T.FailB(b, e.line, e.col)
	END FailOp;

	PROCEDURE^ (inf: Inference) Infer (e: A.Expr): T.Type, NEW;

	PROCEDURE (inf: Inference) InferCall (e: A.CallExpr): T.Type, NEW;
		VAR i: INTEGER; name: Str; t, u: T.Type; pv: ANYPTR; arg: A.Expr; b: Builder;
	BEGIN
		IF e.callee IS A.Ident THEN
			name := e.callee(A.Ident).name;
			IF name^ = "LEN" THEN
				IF e.args.len # 1 THEN Fail("LEN expects one argument", e.line, e.col); RETURN NIL END;
				t := inf.Infer(e.args.Get(0)(A.Expr)); IF ~Ok() THEN RETURN NIL END;
				IF ~(t IS T.Array) THEN Fail("LEN expects an array argument", e.line, e.col); RETURN NIL END;
				RETURN T.intT
			END;
			pv := inf.m.procs.Get(name^);
			IF (pv # NIL) & (pv(C.ProcInfo).ret # NIL) THEN
				FOR i := 0 TO e.args.len - 1 DO
					t := inf.Infer(e.args.Get(i)(A.Expr)); IF ~Ok() THEN RETURN NIL END
				END;
				RETURN pv(C.ProcInfo).ret
			END;
			pv := inf.m.specFunctions.Get(name^);	(* спецфункция (исполняется процедурой rt<Имя>, 10.7) *)
			IF pv # NIL THEN
				FOR i := 0 TO e.args.len - 1 DO
					t := inf.Infer(e.args.Get(i)(A.Expr)); IF ~Ok() THEN RETURN NIL END
				END;
				RETURN pv(C.SpecFunction).ret
			END;
			FailOp("cannot infer the type of function call ", name, "", e);
			RETURN NIL
		END;
		IF (e.callee IS A.Field) & (e.callee(A.Field).base IS A.Ident) & (e.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
			name := e.callee(A.Field).name;
			IF name^ = "GET" THEN
				IF e.args.len = 0 THEN Fail("SYSTEM.GET expects an address", e.line, e.col); RETURN NIL END;
				FOR i := 0 TO e.args.len - 1 DO t := inf.Infer(e.args.Get(i)(A.Expr)); IF ~Ok() THEN RETURN NIL END END;
				RETURN T.intT
			ELSIF name^ = "SIZE" THEN
				IF (e.args.len # 1) OR ~(e.args.Get(0) IS A.Ident) THEN
					Fail("SYSTEM.SIZE expects a type name", e.line, e.col); RETURN NIL
				END;
				arg := e.args.Get(0)(A.Expr);
				t := inf.ResolveTypeName(arg, arg(A.Ident).name); IF ~Ok() THEN RETURN NIL END;
				RETURN T.intT
			ELSIF name^ = "VAL" THEN
				IF (e.args.len # 2) OR ~(e.args.Get(0) IS A.Ident) THEN
					Fail("SYSTEM.VAL expects a type name and an expression", e.line, e.col); RETURN NIL
				END;
				arg := e.args.Get(0)(A.Expr);
				t := inf.ResolveTypeName(arg, arg(A.Ident).name); IF ~Ok() THEN RETURN NIL END;
				u := inf.Infer(e.args.Get(1)(A.Expr)); IF ~Ok() THEN RETURN NIL END;
				RETURN t
			ELSIF name^ = "ADR" THEN
				FOR i := 0 TO e.args.len - 1 DO t := inf.Infer(e.args.Get(i)(A.Expr)); IF ~Ok() THEN RETURN NIL END END;
				RETURN T.intT
			END;
			b := ObvStr.NewBuilder(); b.Add("SYSTEM."); b.AddStr(name); b.Add(" cannot be used in a contract expression");
			T.FailB(b, e.line, e.col);
			RETURN NIL
		END;
		Fail("cannot infer the type of this call in a contract expression", e.line, e.col);
		RETURN NIL
	END InferCall;

	PROCEDURE IsPrim (t: T.Type; kind: INTEGER): BOOLEAN;
	BEGIN
		RETURN T.IsPrimKind(t, kind)
	END IsPrim;

	PROCEDURE (inf: Inference) Infer (e: A.Expr): T.Type, NEW;
		VAR i: INTEGER; t, l, r: T.Type; f: T.Field; par: T.Param; op: Str; b: Builder;
	BEGIN
		IF ~Ok() THEN RETURN NIL END;
		WITH e: A.IntLit DO RETURN T.intT
		| e: A.BoolLit DO RETURN T.boolT
		| e: A.Ident DO
			FOR i := 0 TO inf.p.params.len - 1 DO
				par := inf.p.params.Get(i)(T.Param);
				IF par.name^ = e.name^ THEN RETURN par.type END
			END;
			IF inf.p.locals.Has(e.name^) THEN RETURN inf.p.locals.Get(e.name^)(C.VarInfo).type END;
			IF inf.m.globals.Has(e.name^) THEN RETURN inf.m.globals.Get(e.name^)(C.VarInfo).type END;
			IF inf.p.consts.Has(e.name^) THEN RETURN inf.p.consts.Get(e.name^)(C.ConstValue).type END;
			FailOp("cannot infer the type of ", e.name, "", e);
			RETURN NIL
		| e: A.Field DO
			t := inf.Infer(e.base); IF ~Ok() THEN RETURN NIL END;
			IF ~(t IS T.Record) THEN
				b := ObvStr.NewBuilder(); b.Add("field "); b.Repr(e.name^); b.Add(" is selected from a non-record value");
				T.FailB(b, e.line, e.col); RETURN NIL
			END;
			f := t(T.Record).FieldOf(e.name^); IF ~Ok() THEN RETURN NIL END;
			IF f = NIL THEN
				b := ObvStr.NewBuilder(); b.Add("record "); b.Repr(t.name^); b.Add(" has no field "); b.Repr(e.name^);
				T.FailB(b, e.line, e.col); RETURN NIL
			END;
			RETURN f.type
		| e: A.Index DO
			t := inf.Infer(e.base); IF ~Ok() THEN RETURN NIL END;
			IF ~(t IS T.Array) THEN Fail("index selection requires an array", e.line, e.col); RETURN NIL END;
			l := inf.Infer(e.index); IF ~Ok() THEN RETURN NIL END;
			IF ~IsPrim(l, T.int) THEN Fail("array index must have type INTEGER", e.line, e.col); RETURN NIL END;
			RETURN t(T.Array).elem
		| e: A.CallExpr DO RETURN inf.InferCall(e)
		| e: A.BinOp DO
			l := inf.Infer(e.left); IF ~Ok() THEN RETURN NIL END;
			r := inf.Infer(e.right); IF ~Ok() THEN RETURN NIL END;
			op := e.op;
			IF (op^ = "+") OR (op^ = "-") OR (op^ = "*") OR (op^ = "DIV") OR (op^ = "MOD") THEN
				IF ~(IsPrim(l, T.int) & IsPrim(r, T.int)) THEN FailOp("operator ", op, " requires INTEGER operands", e); RETURN NIL END;
				RETURN T.intT
			ELSIF (op^ = "&") OR (op^ = "OR") OR (op^ = "->") THEN
				IF ~(IsPrim(l, T.bool) & IsPrim(r, T.bool)) THEN FailOp("operator ", op, " requires BOOLEAN operands", e); RETURN NIL END;
				RETURN T.boolT
			ELSIF (op^ = "<") OR (op^ = "<=") OR (op^ = ">") OR (op^ = ">=") THEN
				IF ~(IsPrim(l, T.int) & IsPrim(r, T.int)) THEN FailOp("operator ", op, " requires INTEGER operands", e); RETURN NIL END;
				RETURN T.boolT
			ELSIF (op^ = "=") OR (op^ = "#") THEN
				IF ~((l IS T.Prim) & (r IS T.Prim) & (l.kind = r.kind)) THEN
					FailOp("operator ", op, " requires operands of the same primitive type", e); RETURN NIL
				END;
				RETURN T.boolT
			END;
			FailOp("operator ", op, " is not supported in a runtime assertion", e);
			RETURN NIL
		| e: A.UnOp DO
			t := inf.Infer(e.operand); IF ~Ok() THEN RETURN NIL END;
			IF e.op^ = "-" THEN
				IF ~IsPrim(t, T.int) THEN Fail("unary '-' requires an INTEGER operand", e.line, e.col); RETURN NIL END;
				RETURN T.intT
			ELSIF e.op^ = "~" THEN
				IF ~IsPrim(t, T.bool) THEN Fail("unary '~' requires a BOOLEAN operand", e.line, e.col); RETURN NIL END;
				RETURN T.boolT
			END;
			FailOp("operator ", e.op, " is not supported", e);
			RETURN NIL
		| e: A.OldExpr DO RETURN inf.Infer(e.inner)
		| e: A.ResultExpr DO
			IF inf.p.ret = NIL THEN
				Fail("result is not available in a procedure without a return type", e.line, e.col); RETURN NIL
			END;
			RETURN inf.p.ret
		ELSE
			FailExpr("cannot infer the type of expression ", e, "");
			RETURN NIL
		END
	END Infer;

	PROCEDURE (inf: Inference) TypeExpr (t: T.Type; line, col: INTEGER): A.TypeExpr, NEW;
	(* type_expr: тип локальной копии *)
		VAR at: A.ArrayType; name: Str; b: Builder;
	BEGIN
		IF t IS T.Prim THEN RETURN NewNamed(t.name, line, col)
		ELSIF t IS T.Array THEN
			IF t(T.Array).open THEN Fail("cannot snapshot an old expression of open-array type", line, col); RETURN NIL END;
			NEW(at); A.SetPos(at, line, col); at.lengths := A.NewList(); at.lengths.Add(NewInt(t(T.Array).length, line, col));
			at.elem := inf.TypeExpr(t(T.Array).elem, line, col); IF ~Ok() THEN RETURN NIL END;
			RETURN at
		ELSIF t IS T.Record THEN
			name := inf.NameOf(t);
			IF name = NIL THEN
				b := ObvStr.NewBuilder(); b.Add("cannot snapshot an old expression of unnamed record type "); b.Repr(t.name^);
				T.FailB(b, line, col); RETURN NIL
			END;
			RETURN NewNamed(name, line, col)
		END;
		Fail("cannot declare a local snapshot of this type", line, col);
		RETURN NIL
	END TypeExpr;

	(* --- имена ---------------------------------------------------------- *)

	PROCEDURE UsedNames (m: ObvSema.ModuleInfo; p: C.ProcInfo; d: A.ProcDecl): Map;
		VAR used: Map; i: INTEGER;
	BEGIN
		used := C.NewSet();
		C.InclKeys(used, m.constants); C.InclKeys(used, m.types); C.InclKeys(used, m.globals); C.InclKeys(used, m.procs);
		FOR i := 0 TO m.imports.len - 1 DO C.Incl(used, m.imports.Get(i)) END;
		C.InclKeys(used, p.consts); C.InclKeys(used, p.types); C.InclKeys(used, p.locals);
		FOR i := 0 TO p.params.len - 1 DO C.Incl(used, p.params.Get(i)(T.Param).name) END;
		C.Incl(used, d.name);
		IF genTaken # NIL THEN C.InclKeys(used, genTaken) END;
		FOR i := 0 TO d.vars.len - 1 DO C.Incl(used, d.vars.Get(i)(A.VarDecl).name) END;
		RETURN used
	END UsedNames;

	PROCEDURE FreshName (used: Map; IN base: ARRAY OF CHAR): Str;
	(* rt<Base><n>: в Oberon-07 нет «_» в идентификаторах *)
		VAR n: INTEGER; b: Builder; s: Str;
	BEGIN
		n := 1;
		LOOP
			b := ObvStr.NewBuilder(); b.Add("rt"); b.Char(CAP(base[0])); b.Add(ObvStr.Sub(base, 1, ObvStr.Len(base) - 1)^); b.Int(n);
			s := b.Done();
			IF ~used.Has(s^) THEN C.Incl(used, s); RETURN s END;
			INC(n)
		END
	END FreshName;

	PROCEDURE GetTE (owner: ANYPTR): A.TypeExpr;
	BEGIN
		WITH owner: A.Param DO RETURN owner.type
		| owner: A.VarDecl DO RETURN owner.type
		| owner: A.FieldDecl DO RETURN owner.type
		END
	END GetTE;

	PROCEDURE SetTE (owner: ANYPTR; t: A.TypeExpr);
	BEGIN
		WITH owner: A.Param DO owner.type := t
		| owner: A.VarDecl DO owner.type := t
		| owner: A.FieldDecl DO owner.type := t
		END
	END SetTE;

	PROCEDURE NamedArrayType (m: A.Module; d: A.ProcDecl; inner: A.Expr; inf: Inference; used: Map): A.NamedType;
	(* _named_array_type: имя типа для копии массива фиксированной длины;
		анонимный тип объявления выносится в новый rtArrN *)
		VAR owner: ANYPTR; into, rl: A.List; before, rd, td: A.TypeDecl; i, j, idx: INTEGER; name: Str;
			bt: T.Type; texpr: A.TypeExpr; fd: A.FieldDecl; lists: ARRAY 2 OF A.List; nt: A.NamedType;
	BEGIN
		owner := NIL; into := NIL; before := NIL;
		IF inner IS A.Ident THEN
			name := inner(A.Ident).name;
			FOR i := 0 TO d.params.len - 1 DO
				IF d.params.Get(i)(A.Param).name^ = name^ THEN owner := d.params.Get(i) END
			END;
			FOR i := 0 TO d.vars.len - 1 DO
				IF d.vars.Get(i)(A.VarDecl).name^ = name^ THEN owner := d.vars.Get(i); into := d.types END
			END;
			FOR i := 0 TO m.vars.len - 1 DO
				IF (owner = NIL) & (m.vars.Get(i)(A.VarDecl).name^ = name^) THEN owner := m.vars.Get(i); into := m.types END
			END
		ELSIF inner IS A.Field THEN
			bt := inf.Infer(inner(A.Field).base); IF ~Ok() THEN RETURN NIL END;
			IF ~(bt IS T.Record) THEN RETURN NIL END;
			lists[0] := d.types; lists[1] := m.types;
			rd := NIL; rl := NIL;
			name := inf.NameOf(bt);
			WHILE (name # NIL) & (owner = NIL) DO
				FOR j := 0 TO 1 DO
					FOR i := 0 TO lists[j].len - 1 DO
						td := lists[j].Get(i)(A.TypeDecl);
						IF (td.name^ = name^) & (td.type IS A.RecordType) THEN rd := td; rl := lists[j] END
					END
				END;
				IF rd = NIL THEN RETURN NIL END;
				FOR i := 0 TO rd.type(A.RecordType).fields.len - 1 DO
					fd := rd.type(A.RecordType).fields.Get(i)(A.FieldDecl);
					IF fd.name^ = inner(A.Field).name^ THEN owner := fd; into := rl; before := rd END
				END;
				name := rd.type(A.RecordType).base;
				rd := NIL
			END
		END;
		IF owner = NIL THEN RETURN NIL END;
		texpr := GetTE(owner);
		IF texpr IS A.NamedType THEN RETURN NewNamed(texpr(A.NamedType).name, texpr.line, texpr.col) END;
		IF ~(texpr IS A.ArrayType) OR (into = NIL) THEN RETURN NIL END;
		name := FreshName(used, "arr");
		NEW(td); td.name := name; td.type := texpr; td.exported := FALSE; td.annotations := A.NewList();
		A.SetPos(td, texpr.line, texpr.col);
		idx := into.len;
		IF before # NIL THEN
			i := 0; WHILE (i < into.len) & (into.Get(i) # before) DO INC(i) END;
			IF i < into.len THEN idx := i END
		END;
		Insert(into, idx, td);
		SetTE(owner, NewNamed(name, texpr.line, texpr.col));
		nt := NewNamed(name, texpr.line, texpr.col);
		RETURN nt
	END NamedArrayType;

	(* --- код утверждений ----------------------------------------------- *)

	PROCEDURE ExpandArrayEquality (e: A.Expr; inf: Inference): A.Expr;
	(* a = b над массивами фиксированной длины — поэлементно *)
		VAR l, r, conj, part: A.Expr; t: T.Type; k: INTEGER;
	BEGIN
		IF ~Ok() THEN RETURN e END;
		WITH e: A.BinOp DO
			l := ExpandArrayEquality(e.left, inf);
			r := ExpandArrayEquality(e.right, inf);
			IF ~Ok() THEN RETURN e END;
			IF (e.op^ = "=") OR (e.op^ = "#") THEN
				t := inf.Infer(e.left); IF ~Ok() THEN RETURN e END;
				IF t IS T.Array THEN
					IF t(T.Array).open OR (t(T.Array).length > maxExpandedArray) THEN
						Fail("runtime ASSERT for equality of open or large arrays is not supported", e.line, e.col);
						RETURN e
					END;
					conj := NIL;
					FOR k := 0 TO SHORT(t(T.Array).length) - 1 DO
						part := A.NewBinOp(ObvStr.New("="),
							NewIndex(l, NewInt(k, e.line, e.col), e.line, e.col),
							NewIndex(r, NewInt(k, e.line, e.col), e.line, e.col), e.line, e.col);
						IF conj = NIL THEN conj := part ELSE conj := A.NewBinOp(ObvStr.New("&"), conj, part, e.line, e.col) END
					END;
					IF conj = NIL THEN conj := NewBool(TRUE, e.line, e.col) END;
					IF e.op^ = "=" THEN RETURN conj END;
					RETURN A.NewUnOp(ObvStr.New("~"), conj, e.line, e.col)
				END
			END;
			RETURN A.NewBinOp(e.op, l, r, e.line, e.col)
		| e: A.UnOp DO
			RETURN A.NewUnOp(e.op, ExpandArrayEquality(e.operand, inf), e.line, e.col)
		ELSE RETURN e
		END
	END ExpandArrayEquality;

	PROCEDURE ToCode (e: A.Expr; oldMap: Map; result: Str): A.Expr;
	(* _to_code: old -> rtOldN, result -> rtResultN, P -> Q как ~P OR Q *)
		VAR i: INTEGER; args: A.List; l, r: A.Expr; key: Str; v: ANYPTR;
	BEGIN
		IF ~Ok() THEN RETURN e END;
		WITH e: A.OldExpr DO
			key := KeyOf(e.inner); IF ~Ok() THEN RETURN e END;
			v := NIL; IF oldMap # NIL THEN v := oldMap.Get(key^) END;
			IF v = NIL THEN Fail("old is not allowed in this position", e.line, e.col); RETURN e END;
			RETURN A.NewIdent(v(T.Name).s, e.line, e.col)
		| e: A.ResultExpr DO
			IF result = NIL THEN Fail("result is not available here", e.line, e.col); RETURN e END;
			RETURN A.NewIdent(result, e.line, e.col)
		| e: A.IntLit DO RETURN e
		| e: A.BoolLit DO RETURN e
		| e: A.Ident DO RETURN e
		| e: A.Field DO RETURN NewField(ToCode(e.base, oldMap, result), e.name, e.line, e.col)
		| e: A.Index DO RETURN NewIndex(ToCode(e.base, oldMap, result), ToCode(e.index, oldMap, result), e.line, e.col)
		| e: A.CallExpr DO
			l := ToCode(e.callee, oldMap, result);
			IF (e.callee IS A.Ident) & ((e.callee(A.Ident).name^ = "COUNT") OR (e.callee(A.Ident).name^ = "PERM")) THEN
				IF e.callee(A.Ident).name^ = "COUNT" THEN needCount := TRUE; l := A.NewIdent(ObvStr.New("rtCount"), e.callee.line, e.callee.col)
				ELSE needCount := TRUE; needPerm := TRUE; l := A.NewIdent(ObvStr.New("rtPerm"), e.callee.line, e.callee.col)
				END
			END;
			IF (genNames # NIL) & (e.callee IS A.Ident) & genNames.Has(e.callee(A.Ident).name^) THEN
				l := A.NewIdent(genNames.Get(e.callee(A.Ident).name^)(T.Name).s, e.callee.line, e.callee.col)
			END;
			args := A.NewList();
			FOR i := 0 TO e.args.len - 1 DO args.Add(ToCode(e.args.Get(i)(A.Expr), oldMap, result)) END;
			RETURN NewCall(l, args, e.line, e.col)
		| e: A.BinOp DO
			l := ToCode(e.left, oldMap, result); r := ToCode(e.right, oldMap, result);
			IF e.op^ = "->" THEN
				RETURN A.NewBinOp(ObvStr.New("OR"), A.NewUnOp(ObvStr.New("~"), l, e.line, e.col), r, e.line, e.col)
			END;
			RETURN A.NewBinOp(e.op, l, r, e.line, e.col)
		| e: A.UnOp DO RETURN A.NewUnOp(e.op, ToCode(e.operand, oldMap, result), e.line, e.col)
		ELSE
			FailExpr("cannot translate expression ", e, " into runtime code");
			RETURN e
		END
	END ToCode;

	(* --- операторы ------------------------------------------------------ *)

	PROCEDURE^ TransformList (l: A.List; VAR c: Ctx): A.List;

	PROCEDURE Transform (s: A.Stmt; VAR c: Ctx; out: A.List);
		VAR i: INTEGER; ec: EnsureCode; id: A.Ident; ret: A.Return; b: Builder;
			br, nbr: A.IfBranch; nif: A.If; nw: A.While; cb, ncb: A.CaseBranch; ncase: A.Case; nf: A.For; nr: A.Repeat;
	BEGIN
		IF ~Ok() THEN RETURN END;
		WITH s: A.Return DO
			IF c.isFunction THEN
				IF s.value = NIL THEN
					b := ObvStr.NewBuilder(); b.Add("function "); b.Repr(c.fname^); b.Add(" has a RETURN without a value");
					T.FailB(b, s.line, s.col); RETURN
				END;
				id := NIL;
				IF c.needsResult THEN
					id := A.NewIdent(c.resultName, s.line, s.col);
					out.Add(NewAssign(id, s.value, s.line, s.col))
				END;
				FOR i := 0 TO c.ensures.len - 1 DO
					ec := c.ensures.Get(i)(EnsureCode);
					out.Add(NewAssert(ec.expr, ec.tag, ec.line, ec.col))
				END;
				NEW(ret); A.SetPos(ret, s.line, s.col);
				IF id # NIL THEN ret.value := id ELSE ret.value := s.value END;
				out.Add(ret)
			ELSE
				b := ObvStr.NewBuilder(); b.Add("procedure "); b.Repr(c.fname^);
				b.Add(" has a RETURN (not allowed in a proper procedure)");
				T.FailB(b, s.line, s.col)
			END
		| s: A.If DO
			NEW(nif); A.SetPos(nif, s.line, s.col); nif.branches := A.NewList();
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch);
				NEW(nbr); nbr.cond := br.cond; nbr.body := TransformList(br.body, c);
				nif.branches.Add(nbr)
			END;
			nif.elseBody := TransformList(s.elseBody, c);
			out.Add(nif)
		| s: A.While DO
			NEW(nw); A.SetPos(nw, s.line, s.col); nw.cond := s.cond; nw.body := TransformList(s.body, c);
			nw.loopAnnotation := NIL;	(* While(cond, body, pos): аннотация цикла теряется, как в Python *)
			out.Add(nw)
		| s: A.Case DO
			NEW(ncase); A.SetPos(ncase, s.line, s.col); ncase.expr := s.expr; ncase.branches := A.NewList();
			FOR i := 0 TO s.branches.len - 1 DO
				cb := s.branches.Get(i)(A.CaseBranch);
				NEW(ncb); A.SetPos(ncb, cb.line, cb.col); ncb.labels := cb.labels; ncb.body := TransformList(cb.body, c);
				ncase.branches.Add(ncb)
			END;
			ncase.elseBody := TransformList(s.elseBody, c); ncase.hasElse := s.hasElse;
			out.Add(ncase)
		| s: A.For DO
			NEW(nf); A.SetPos(nf, s.line, s.col); nf.var := s.var; nf.start := s.start; nf.end := s.end; nf.step := s.step;
			nf.body := TransformList(s.body, c);
			out.Add(nf)
		| s: A.Repeat DO
			NEW(nr); A.SetPos(nr, s.line, s.col); nr.body := TransformList(s.body, c); nr.cond := s.cond;
			nr.loopAnnotation := NIL;
			out.Add(nr)
		ELSE out.Add(s)
		END
	END Transform;

	PROCEDURE TransformList (l: A.List; VAR c: Ctx): A.List;
		VAR out: A.List; i: INTEGER;
	BEGIN
		out := A.NewList();
		IF l # NIL THEN
			FOR i := 0 TO l.len - 1 DO Transform(l.Get(i)(A.Stmt), c, out) END
		END;
		RETURN out
	END TransformList;

	(* --- процедура ------------------------------------------------------ *)

	(* --- спецфункции как процедуры (TASK.md 10.x) -------------------------
		Призрачная спецфункция (function:/definition:), которую вызывает
		инструментируемый контракт, становится обычной процедурой Oberon-07 с
		тем же именем: ITE(c, a, b) — IF c THEN r := a ELSE r := b END,
		рекурсия сохраняется (завершимость доказывает measure:), параметры —
		значения (массивы — ARRAY OF INTEGER). Кванторы не исполняются. *)

	PROCEDURE IsIte (e: A.Expr): BOOLEAN;
	BEGIN
		RETURN (e IS A.CallExpr) & (e(A.CallExpr).callee IS A.Ident)
			& (e(A.CallExpr).callee(A.Ident).name^ = "ITE") & (e(A.CallExpr).args.len = 3)
	END IsIte;

	PROCEDURE HasIte (e: A.Expr): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		IF IsIte(e) THEN RETURN TRUE END;
		WITH e: A.OldExpr DO RETURN HasIte(e.inner)
		| e: A.QuantExpr DO RETURN HasIte(e.domain) OR HasIte(e.body)
		| e: A.Field DO RETURN HasIte(e.base)
		| e: A.Index DO RETURN HasIte(e.base) OR HasIte(e.index)
		| e: A.CallExpr DO
			IF HasIte(e.callee) THEN RETURN TRUE END;
			FOR i := 0 TO e.args.len - 1 DO IF HasIte(e.args.Get(i)(A.Expr)) THEN RETURN TRUE END END;
			RETURN FALSE
		| e: A.BinOp DO RETURN HasIte(e.left) OR HasIte(e.right)
		| e: A.UnOp DO RETURN HasIte(e.operand)
		ELSE RETURN FALSE
		END
	END HasIte;

	PROCEDURE SpecCalls (e: A.Expr; spec: Map; out: A.Names);
	(* имена спецфункций из spec, вызванные в e, в порядке обхода *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.OldExpr DO SpecCalls(e.inner, spec, out)
		| e: A.QuantExpr DO SpecCalls(e.domain, spec, out); SpecCalls(e.body, spec, out)
		| e: A.Field DO SpecCalls(e.base, spec, out)
		| e: A.Index DO SpecCalls(e.base, spec, out); SpecCalls(e.index, spec, out)
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) & spec.Has(e.callee(A.Ident).name^) THEN out.Add(e.callee(A.Ident).name) END;
			SpecCalls(e.callee, spec, out);
			FOR i := 0 TO e.args.len - 1 DO SpecCalls(e.args.Get(i)(A.Expr), spec, out) END
		| e: A.BinOp DO SpecCalls(e.left, spec, out); SpecCalls(e.right, spec, out)
		| e: A.UnOp DO SpecCalls(e.operand, spec, out)
		ELSE
		END
	END SpecCalls;

	PROCEDURE HasQuant (e: A.Expr): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.QuantExpr DO RETURN TRUE
		| e: A.OldExpr DO RETURN HasQuant(e.inner)
		| e: A.Field DO RETURN HasQuant(e.base)
		| e: A.Index DO RETURN HasQuant(e.base) OR HasQuant(e.index)
		| e: A.CallExpr DO
			IF HasQuant(e.callee) THEN RETURN TRUE END;
			FOR i := 0 TO e.args.len - 1 DO IF HasQuant(e.args.Get(i)(A.Expr)) THEN RETURN TRUE END END;
			RETURN FALSE
		| e: A.BinOp DO RETURN HasQuant(e.left) OR HasQuant(e.right)
		| e: A.UnOp DO RETURN HasQuant(e.operand)
		ELSE RETURN FALSE
		END
	END HasQuant;

	PROCEDURE NeedSpec (name: Str; info: ObvSema.ModuleInfo; spec: Map; line, col: INTEGER);
	(* name и всё, что вызывает её определение, — в genOrder (зависимости раньше) *)
		VAR fn: C.SpecFunction; calls: A.Names; i: INTEGER; b: Builder; used: Map; n: INTEGER; pname: Str;
	BEGIN
		IF ~Ok() OR genSeen.Has(name^) THEN RETURN END;
		C.Incl(genSeen, name);
		fn := info.specFunctions.Get(name^)(C.SpecFunction);
		IF (fn.kind^ # "ghost") OR (fn.body = NIL) OR HasQuant(fn.body) THEN
			Fail("runtime ASSERT instrumentation does not support quantified or specification-helper expressions", line, col);
			RETURN
		END;
		calls := A.NewNames(); SpecCalls(fn.body, spec, calls);
		FOR i := 0 TO calls.len - 1 DO
			IF calls.Get(i)^ # name^ THEN NeedSpec(calls.Get(i), info, spec, line, col) END
		END;
		IF ~Ok() THEN RETURN END;
		IF fn.recursive & (fn.measure = NIL) THEN
			b := ObvStr.NewBuilder(); b.Add("specification function "); b.Repr(name^); b.Add(" is recursive without a measure");
			T.FailB(b, line, col); RETURN
		END;
		used := C.NewSet();
		C.InclKeys(used, info.constants); C.InclKeys(used, info.types); C.InclKeys(used, info.globals);
		C.InclKeys(used, info.procs); C.InclKeys(used, info.specFunctions);
		FOR i := 0 TO info.imports.len - 1 DO C.Incl(used, info.imports.Get(i)) END;
		n := 0;
		REPEAT
			b := ObvStr.NewBuilder(); b.Add("rt"); b.AddStr(name); IF n > 0 THEN b.Int(n) END; pname := b.Done(); INC(n)
		UNTIL ~used.Has(pname^) & ~genTaken.Has(pname^);
		C.Incl(genTaken, pname); genNames.Put(name^, T.Box(pname));
		genOrder.Add(fn)
	END NeedSpec;

	PROCEDURE^ LowerTo (e: A.Expr; target: Str; out: A.List; VAR g: GenCtx);

	PROCEDURE ShortCircuit (e: A.Expr): BOOLEAN;
	BEGIN
		RETURN (e IS A.BinOp) & HasIte(e(A.BinOp).right)
			& ((e(A.BinOp).op^ = "&") OR (e(A.BinOp).op^ = "OR") OR (e(A.BinOp).op^ = "->"))
	END ShortCircuit;

	PROCEDURE LowerExpr (e: A.Expr; out: A.List; VAR g: GenCtx): A.Expr;
	(* выражение без ITE; вычисления ITE — операторы в out до него *)
		VAR t: T.Type; name: Str; v: A.VarDecl; i: INTEGER; args: A.List; l, r: A.Expr;
	BEGIN
		IF ~Ok() THEN RETURN e END;
		IF ~HasIte(e) THEN RETURN ToCode(e, NIL, NIL) END;
		IF IsIte(e) OR ShortCircuit(e) THEN
			t := C.InferSpecType(e, g.env, g.spec, g.where); IF ~Ok() THEN RETURN e END;
			name := FreshName(g.used, "ite");
			NEW(v); v.name := name; v.type := NewNamed(t.name, e.line, e.col); v.exported := FALSE; A.SetPos(v, e.line, e.col);
			g.vars.Add(v);
			LowerTo(e, name, out, g);
			RETURN A.NewIdent(name, e.line, e.col)
		END;
		WITH e: A.Field DO RETURN NewField(LowerExpr(e.base, out, g), e.name, e.line, e.col)
		| e: A.Index DO
			l := LowerExpr(e.base, out, g); r := LowerExpr(e.index, out, g);
			RETURN NewIndex(l, r, e.line, e.col)
		| e: A.CallExpr DO
			l := LowerExpr(e.callee, out, g); args := A.NewList();
			FOR i := 0 TO e.args.len - 1 DO args.Add(LowerExpr(e.args.Get(i)(A.Expr), out, g)) END;
			RETURN NewCall(l, args, e.line, e.col)
		| e: A.BinOp DO
			l := LowerExpr(e.left, out, g); r := LowerExpr(e.right, out, g);
			IF e.op^ = "->" THEN
				RETURN A.NewBinOp(ObvStr.New("OR"), A.NewUnOp(ObvStr.New("~"), l, e.line, e.col), r, e.line, e.col)
			END;
			RETURN A.NewBinOp(e.op, l, r, e.line, e.col)
		| e: A.UnOp DO RETURN A.NewUnOp(e.op, LowerExpr(e.operand, out, g), e.line, e.col)
		ELSE
			FailExpr("cannot translate expression ", e, " into runtime code");
			RETURN e
		END
	END LowerExpr;

	PROCEDURE LowerTo (e: A.Expr; target: Str; out: A.List; VAR g: GenCtx);
	(* операторы, присваивающие target значение e; ветви ITE и правые части
		&, OR, -> с ITE вычисляются только при нужном условии *)
		VAR nif: A.If; br: A.IfBranch; c: A.Expr; bin: A.BinOp; ce: A.CallExpr;
	BEGIN
		IF ~Ok() THEN RETURN END;
		IF IsIte(e) OR ShortCircuit(e) THEN
			NEW(nif); A.SetPos(nif, e.line, e.col); nif.branches := A.NewList(); nif.elseBody := A.NewList();
			NEW(br); br.body := A.NewList(); nif.branches.Add(br);
			IF IsIte(e) THEN
				ce := e(A.CallExpr);
				br.cond := LowerExpr(ce.args.Get(0)(A.Expr), out, g);
				LowerTo(ce.args.Get(1)(A.Expr), target, br.body, g);
				LowerTo(ce.args.Get(2)(A.Expr), target, nif.elseBody, g)
			ELSE
				bin := e(A.BinOp);
				c := LowerExpr(bin.left, out, g); br.cond := c;
				IF bin.op^ = "OR" THEN
					br.body.Add(NewAssign(A.NewIdent(target, e.line, e.col), NewBool(TRUE, e.line, e.col), e.line, e.col));
					LowerTo(bin.right, target, nif.elseBody, g)
				ELSE
					LowerTo(bin.right, target, br.body, g);
					nif.elseBody.Add(NewAssign(A.NewIdent(target, e.line, e.col), NewBool(bin.op^ = "->", e.line, e.col), e.line, e.col))
				END
			END;
			out.Add(nif)
		ELSE
			c := LowerExpr(e, out, g);
			out.Add(NewAssign(A.NewIdent(target, e.line, e.col), c, e.line, e.col))
		END
	END LowerTo;

	PROCEDURE SpecProc (fn: C.SpecFunction; info: ObvSema.ModuleInfo; spec: Map): A.ProcDecl;
		VAR pd: A.ProcDecl; i: INTEGER; tp: T.Param; prm: A.Param; at: A.ArrayType; g: GenCtx; res: Str;
			ret: A.Return; rv: A.VarDecl; key: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		NEW(pd); A.SetPos(pd, fn.line, fn.col); pd.name := genNames.Get(fn.name^)(T.Name).s; pd.exported := FALSE;
		pd.params := A.NewList(); pd.consts := A.NewList(); pd.types := A.NewList(); pd.vars := A.NewList();
		pd.body := A.NewList(); pd.annotations := A.NewList(); pd.nested := A.NewList();
		g.used := C.NewSet(); g.env := ObvMap.New(); g.spec := info.specFunctions; g.vars := pd.vars;
		g.where := C.Cat("definition of ", fn.name^);
		C.InclKeys(g.used, info.constants); C.InclKeys(g.used, info.types); C.InclKeys(g.used, info.globals);
		C.InclKeys(g.used, info.procs); C.InclKeys(g.used, info.specFunctions);
		FOR i := 0 TO info.constants.Slots() - 1 DO
			IF info.constants.At(i, key, v, x) THEN g.env.Put(key^, v(C.ConstValue).type) END
		END;
		FOR i := 0 TO fn.params.len - 1 DO
			tp := fn.params.Get(i)(T.Param);
			C.Incl(g.used, tp.name); g.env.Put(tp.name^, tp.type);
			NEW(prm); A.SetPos(prm, tp.line, tp.col); prm.name := tp.name; prm.byVar := FALSE; prm.inMode := FALSE;
			IF tp.type IS T.Array THEN
				NEW(at); A.SetPos(at, tp.line, tp.col); at.lengths := A.NewList(); at.lengths.Add(NIL);
				at.elem := NewNamed(tp.type(T.Array).elem.name, tp.line, tp.col);
				prm.type := at
			ELSE prm.type := NewNamed(tp.type.name, tp.line, tp.col)
			END;
			pd.params.Add(prm)
		END;
		pd.returnType := NewNamed(fn.ret.name, fn.line, fn.col);
		res := FreshName(g.used, "result");
		NEW(rv); rv.name := res; rv.type := NewNamed(fn.ret.name, fn.line, fn.col); rv.exported := FALSE; A.SetPos(rv, fn.line, fn.col);
		pd.vars.Add(rv);
		LowerTo(fn.body, res, pd.body, g);
		NEW(ret); A.SetPos(ret, fn.line, fn.col); ret.value := A.NewIdent(res, fn.line, fn.col);
		pd.body.Add(ret);
		RETURN pd
	END SpecProc;

	PROCEDURE Tag (IN kind: ARRAY OF CHAR; i: INTEGER): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(kind); b.Add(" #"); b.Int(i + 1);
		RETURN b.Done()
	END Tag;

	PROCEDURE InstrumentProc (d: A.ProcDecl; p: C.ProcInfo; info: ObvSema.ModuleInfo; m: A.Module);
		VAR requires, ensures, olds, nodes, codeReq, snaps, body: A.List; spec: Map; i, j: INTEGER;
			inf: Inference; used, seen, oldMap: Map; node: A.OldExpr; key: Str; t: T.Type; te: A.TypeExpr;
			oi: OldInfo; v: A.VarDecl; c: Ctx; ec: EnsureCode; e: A.Expr;
			k: ObvMap.Key; val: ANYPTR; x: LONGINT; bad: BOOLEAN; calls: A.Names;
	BEGIN
		requires := p.contract.requires; ensures := p.contract.ensures;
		IF (requires.len = 0) & (ensures.len = 0) THEN RETURN END;
		(* помощники — настоящие функции Oberon-07; нельзя только призрачные *)
		spec := C.NewSet();
		FOR i := 0 TO info.specFunctions.Slots() - 1 DO
			IF info.specFunctions.At(i, k, val, x) & ~info.helperProcs.Has(k^) THEN spec.Put(k^, NIL) END
		END;
		bad := FALSE;
		FOR i := 0 TO requires.len - 1 DO bad := bad OR HasQuant(requires.Get(i)(A.Expr)) END;
		FOR i := 0 TO ensures.len - 1 DO bad := bad OR HasQuant(ensures.Get(i)(A.Expr)) END;
		IF bad OR StmtsUseSpec(d.body, spec) THEN
			Fail("runtime ASSERT instrumentation does not support quantified or specification-helper expressions", p.line, p.col);
			RETURN
		END;
		calls := A.NewNames();
		FOR i := 0 TO requires.len - 1 DO SpecCalls(requires.Get(i)(A.Expr), spec, calls) END;
		FOR i := 0 TO ensures.len - 1 DO SpecCalls(ensures.Get(i)(A.Expr), spec, calls) END;
		FOR i := 0 TO calls.len - 1 DO NeedSpec(calls.Get(i), info, spec, p.line, p.col) END;
		IF ~Ok() THEN RETURN END;
		bad := FALSE;
		FOR i := 0 TO requires.len - 1 DO bad := bad OR HasIte(requires.Get(i)(A.Expr)) END;
		FOR i := 0 TO ensures.len - 1 DO bad := bad OR HasIte(ensures.Get(i)(A.Expr)) END;
		IF bad THEN Fail("runtime ASSERT instrumentation does not support ITE in a contract; use a specification function", p.line, p.col); RETURN END;
		FOR i := 0 TO requires.len - 1 DO
			IF Contains(requires.Get(i)(A.Expr), kOld) THEN Fail("old is not allowed in a requires clause", p.line, p.col); RETURN END
		END;
		FOR i := 0 TO requires.len - 1 DO
			IF Contains(requires.Get(i)(A.Expr), kResult) THEN Fail("result is not allowed in a requires clause", p.line, p.col); RETURN END
		END;

		inf := NewInference(info, p);
		c.isFunction := p.ret # NIL;
		used := UsedNames(info, p, d);

		(* уникальные операнды old из ensures; вложенные old — значения при входе *)
		olds := A.NewList(); seen := C.NewSet(); oldMap := ObvMap.New();
		FOR i := 0 TO ensures.len - 1 DO
			nodes := A.NewList(); OuterOld(ensures.Get(i)(A.Expr), nodes);
			FOR j := 0 TO nodes.len - 1 DO
				node := nodes.Get(j)(A.OldExpr);
				IF Contains(node.inner, kResult) THEN
					Fail("old result is not supported by the preprocessor", node.line, node.col); RETURN
				END;
				key := KeyOf(node.inner); IF ~Ok() THEN RETURN END;
				IF ~seen.Has(key^) THEN
					C.Incl(seen, key);
					t := inf.Infer(node.inner); IF ~Ok() THEN RETURN END;
					te := NIL;
					IF (t IS T.Array) & ~t(T.Array).open THEN
						te := NamedArrayType(m, d, node.inner, inf, used); IF ~Ok() THEN RETURN END
					END;
					IF te = NIL THEN te := inf.TypeExpr(t, node.line, node.col); IF ~Ok() THEN RETURN END END;
					NEW(oi); oi.name := FreshName(used, "old"); oi.inner := Flatten(node.inner); IF ~Ok() THEN RETURN END;
					oi.line := node.line; oi.col := node.col;
					olds.Add(oi); oldMap.Put(key^, T.Box(oi.name));
					NEW(v); v.name := oi.name; v.type := te; v.exported := FALSE; A.SetPos(v, node.line, node.col);
					d.vars.Add(v)
				END
			END
		END;

		c.needsResult := FALSE;
		IF c.isFunction THEN
			FOR i := 0 TO ensures.len - 1 DO IF Contains(ensures.Get(i)(A.Expr), kResult) THEN c.needsResult := TRUE END END
		END;
		c.resultName := NIL;
		IF c.needsResult THEN
			c.resultName := FreshName(used, "result");
			te := inf.TypeExpr(p.ret, p.line, p.col); IF ~Ok() THEN RETURN END;
			NEW(v); v.name := c.resultName; v.type := te; v.exported := FALSE; A.SetPos(v, p.line, p.col);
			d.vars.Add(v)
		END;

		codeReq := A.NewList();
		FOR i := 0 TO requires.len - 1 DO
			e := requires.Get(i)(A.Expr);
			codeReq.Add(NewAssert(ToCode(e, NIL, NIL), Tag("requires", i), e.line, e.col)); IF ~Ok() THEN RETURN END
		END;
		c.ensures := A.NewList();
		FOR i := 0 TO ensures.len - 1 DO
			e := ensures.Get(i)(A.Expr);
			NEW(ec); ec.expr := ToCode(ExpandArrayEquality(e, inf), oldMap, c.resultName); IF ~Ok() THEN RETURN END;
			ec.line := e.line; ec.col := e.col; ec.tag := Tag("ensures", i);
			c.ensures.Add(ec)
		END;
		snaps := A.NewList();
		FOR i := 0 TO olds.len - 1 DO
			oi := olds.Get(i)(OldInfo);
			snaps.Add(NewAssign(A.NewIdent(oi.name, oi.line, oi.col), ToCode(oi.inner, NIL, NIL), oi.line, oi.col));
			IF ~Ok() THEN RETURN END
		END;
		c.fname := p.name;
		body := TransformList(d.body, c); IF ~Ok() THEN RETURN END;
		IF ~c.isFunction THEN
			FOR i := 0 TO c.ensures.len - 1 DO
				ec := c.ensures.Get(i)(EnsureCode); body.Add(NewAssert(ec.expr, ec.tag, ec.line, ec.col))
			END
		END;
		d.body := codeReq; d.body.AddAll(snaps); d.body.AddAll(body)
	END InstrumentProc;

	PROCEDURE InsertMultiset (m: A.Module);
	(* COUNT(a, v, lo, hi) и PERM(a, b, lo, hi) контрактов (TASK.md 10.11) исполняются процедурами rtCount/rtPerm:
		число k из [lo, hi) с a[k] = v; PERM — для каждого a[k] из отрезка счёт в a и в b совпадает (длины отрезков
		равны, поэтому в b нет других значений). Текст разбирается ObvO7Parse и вставляется в начало процедур. *)
		VAR b: Builder; h: A.Module; err: ObvErrors.Error; i: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("MODULE rtMultiset;"); b.Char(0AX);
		b.Add("PROCEDURE rtCount(a: ARRAY OF INTEGER; v, lo, hi: INTEGER): INTEGER;"); b.Char(0AX);
		b.Add("  VAR k, c: INTEGER;"); b.Char(0AX);
		b.Add("BEGIN c := 0; k := lo;"); b.Char(0AX);
		b.Add("  WHILE k < hi DO IF a[k] = v THEN INC(c) END; INC(k) END"); b.Char(0AX);
		b.Add("  RETURN c"); b.Char(0AX);
		b.Add("END rtCount;"); b.Char(0AX);
		IF needPerm THEN
			b.Add("PROCEDURE rtPerm(a, b: ARRAY OF INTEGER; lo, hi: INTEGER): BOOLEAN;"); b.Char(0AX);
			b.Add("  VAR k: INTEGER; ok: BOOLEAN;"); b.Char(0AX);
			b.Add("BEGIN ok := TRUE; k := lo;"); b.Char(0AX);
			b.Add("  WHILE ok & (k < hi) DO ok := rtCount(a, a[k], lo, hi) = rtCount(b, a[k], lo, hi); INC(k) END"); b.Char(0AX);
			b.Add("  RETURN ok"); b.Char(0AX);
			b.Add("END rtPerm;"); b.Char(0AX)
		END;
		b.Add("END rtMultiset."); b.Char(0AX);
		ObvO7Parse.ParseModule(b.Done(), h, err);
		IF err # NIL THEN Fail("internal: COUNT/PERM helpers do not parse", 0, 0); RETURN END;
		FOR i := 0 TO h.procs.len - 1 DO Insert(m.procs, i, h.procs.Get(i)) END
	END InsertMultiset;

	PROCEDURE InstrumentSource* (src: Str; out: Builder): INTEGER;
	(** instrument_source: разбор, семантика, инструментирование и печать;
		в out — текст или строка ошибки с LF. 0 или 1. *)
		VAR m: A.Module; err: ObvErrors.Error; info: ObvSema.ModuleInfo; i: INTEGER; d: A.ProcDecl; pv: ANYPTR;
			text: Builder;
	BEGIN
		T.Reset();
		ObvO7Parse.ParseModule(src, m, err);
		IF err = NIL THEN
			ObvSema.Analyze(m, ObvStr.New("<input>"), ObvStubs.NewLoader(A.NewNames()), info);
			err := T.err
		END;
		genSeen := C.NewSet(); genOrder := A.NewList(); genNames := ObvMap.New(); genTaken := C.NewSet(); needCount := FALSE; needPerm := FALSE;
		IF err = NIL THEN
			i := 0;
			WHILE Ok() & (i < m.procs.len) DO
				d := m.procs.Get(i)(A.ProcDecl);
				pv := info.procs.Get(d.name^);
				IF (pv # NIL) & ~pv(C.ProcInfo).isModuleBody THEN InstrumentProc(d, pv(C.ProcInfo), info, m) END;
				INC(i)
			END;
			i := 0;
			WHILE Ok() & (i < genOrder.len) DO
				Insert(m.procs, i, SpecProc(genOrder.Get(i)(C.SpecFunction), info, NIL)); INC(i)
			END;
			IF Ok() & needCount THEN InsertMultiset(m) END;
			err := T.err
		END;
		IF err = NIL THEN
			text := ObvStr.NewBuilder();
			ObvPrinter.ModuleToSource(m, text, err);
			IF err = NIL THEN out.AddStr(text.Done()); RETURN 0 END
		END;
		ObvErrors.Format(err, out); out.Char(0AX);
		RETURN 1
	END InstrumentSource;

	(* --- команда -------------------------------------------------------- *)

	PROCEDURE GetPar (OUT s: ARRAY OF CHAR);
	(* как ObvCli.GetPar *)
		VAR p: DevCommanders.Par; rd: TextModels.Reader; n: INTEGER;
	BEGIN
		s := ""; p := DevCommanders.par;
		IF p # NIL THEN
			DevCommanders.par := NIL;
			rd := p.text.NewReader(NIL); rd.SetPos(p.beg); n := 0; rd.Read;
			WHILE (~rd.eot) & (rd.Pos() <= p.end) & (n < LEN(s) - 1) DO
				s[n] := rd.char; INC(n); rd.Read
			END;
			s[n] := 0X
		END
	END GetPar;

	PROCEDURE Token (IN s: ARRAY OF CHAR; VAR i: INTEGER; OUT t: ARRAY OF CHAR);
		VAR n: INTEGER;
	BEGIN
		WHILE (s[i] = " ") OR (s[i] = 9X) DO INC(i) END;
		n := 0;
		WHILE (s[i] > " ") & (n < LEN(t) - 1) DO t[n] := s[i]; INC(n); INC(i) END;
		t[n] := 0X
	END Token;

	PROCEDURE Run*;
	(** ObvInstrument.Run IN OUT *)
		VAR par: ARRAY 4096 OF CHAR; in, outPath: ARRAY 2048 OF CHAR; i, st: INTEGER;
			out: Builder; raw, bytes: ObvBuf.Buffer;
	BEGIN
		GetPar(par); i := 0; Token(par, i, in); Token(par, i, outPath);
		IF (in = "") OR (outPath = "") THEN ObvRun.SetStatus(2); RETURN END;
		out := ObvStr.NewBuilder(); raw := ObvBuf.New();
		IF ObvJsonIo.ReadFile(in, raw) THEN st := InstrumentSource(ObvStr.Decode(raw, TRUE), out)
		ELSE out.Add("error: cannot read file"); out.Char(0AX); st := 2
		END;
		bytes := ObvBuf.New(); out.Encode(bytes);
		IF ~ObvJsonIo.WriteFile(outPath, bytes.data^, bytes.len) THEN st := 2 END;
		ObvRun.SetStatus(st)
	END Run;

END ObvInstrument.
