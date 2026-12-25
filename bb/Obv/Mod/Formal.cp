MODULE ObvFormal;
(** Внутренний DSL контрактов (--dialect cp, docs/discussion/formal-module.md): контракты — обычные вызовы
	модуля Formal (examples/formal/Formal.cp) внутри IF Formal.check THEN ... END. Компилятор BlackBox
	проверяет их типы; при Formal.check = FALSE код не порождается. Здесь (при разборе, до ObvCpLower)
	блоки превращаются в контракты существующего конвейера:
		- Formal.Requires(c) / Formal.Ensures(c) на верхнем уровне тела — (*@ requires/ensures: c *);
		- Formal.Invariant(c) / Formal.Decreases(v) в ведущих блоках тела WHILE/REPEAT — аннотация головы цикла;
		- Formal.Decreases(v) на верхнем уровне тела — (*@ decreases: v *), мера рекурсии процедуры (TASK.md 13.9);
		- Formal.Implies(a, b) — a -> b; Formal.ResultInt()/ResultBool() — result; Formal.OldInt(e)/OldBool(e) — old(e);
		- Formal.AnyInt() — новая переменная под квантором всеобщности над всем предложением; x := Formal.AnyInt()
		  в блоке связывает призрачную локальную x: каждое предложение, где она встречается, — FORALL x;
		- присваивание в блоке — призрачный код (остаётся кодом для верификатора); цель — локальная, которую код
		  вне блоков не читает и не пишет; ведущие присваивания верхнего уровня x := e — снимки: в requires/ensures
		  x заменяется на old(e);
		- процедура с Formal.Pure в ведущем блоке — рекурсивная функция спецификаций (function/definition/measure:
		  тело — IF/ELSIF/ELSE и RETURN, мера — Formal.Decreases); из модуля удаляется;
		- процедура с Formal.Lemma — лемма (lemma: (R1) & ... -> (E1) & ...; lean: из Formal.Lean); удаляется;
		  вызов леммы в блоке — экземпляр леммы с фактическими параметрами, призрачный ASSERT (tag "check",
		  ghost): верификатор предполагает его (ObvVc), сама лемма — отдельное обязательство.
	Псевдоним импорта — любой (IMPORT F := Formal). *)

	IMPORT ObvStr, ObvBuf, ObvJsonIo, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Lemma = POINTER TO RECORD
			name: Str;
			params: A.Names;
			req, ens: A.Expr	(* гипотезы (NIL — нет) и заключение *)
		END;
		Ctx = POINTER TO RECORD	(* одна процедура *)
			pr: A.ProcDecl;
			univ: A.Names;	(* призрачные локальные x := Formal.AnyInt() *)
			ghosts: A.Names;	(* цели присваиваний в блоках *)
			snapNames: A.Names; snapVals: A.List;	(* снимки верхнего уровня: имя -> выражение *)
			used: A.Names;	(* универсальные переменные текущего предложения *)
			body: A.List;	(* тело процедуры (до разбора блоков) *)
			post, contract: BOOLEAN;	(* текущее предложение — ensures (result, old); requires/ensures (снимки -> old) *)
			spec: BOOLEAN	(* процедура-контракт (Formal.Contract) *)
		END;
		Carried* = POINTER TO RECORD	(** для ObvStubGen: контракт или функция спецификаций, полученные из блоков *)
			proc*: Str;	(** процедура (контракт) или функция спецификаций *)
			kw*: Str;	(** "requires" | "ensures" | "modifies" | "pure" *)
			ann*: A.List;	(** of A.Annotation: текст (для "pure" — function/definition/measure) *)
			exprs*: A.List;	(** of A.Expr: выражения для разбора имён (для "pure" — определение и мера) *)
			params*: A.Names;	(** "pure" и предложения процедуры-контракта (Formal.Contract): параметры *)
			modes*: A.Names;	(** процедура-контракт: "VAR" | "IN" | "" по параметрам *)
			line*: INTEGER
		END;

	VAR
		alias: Str;	(* "Formal" или псевдоним; NIL — модуль Formal не импортирован *)
		err*: Str; errLine*, errCol*: INTEGER;	(** первая ошибка (сбрасывается Reset) *)
		removed: A.Names;	(* процедуры-спецификации и леммы: из модуля удаляются *)
		blocks: A.List;	(* аннотации function/definition/measure/lemma/lean *)
		lemmas: A.List;	(* of Lemma *)
		fresh: INTEGER;
		carried*: A.List;	(** of Carried: контракты и функции спецификаций модуля (сбрасывается Reset) *)
		specs: A.Names;	(* процедуры-контракты (Formal.Contract) *)
		typeSpecs*: A.Names;	(** процедуры-контракты процедурных типов (X_Contract, X — тип): для ObvStubGen *)
		linTypes*: A.Names;	(** владение (13.10): линейные типы политики модуля (Formal.Linear) *)
		ownT*, ownF*: A.Names;	(** Formal.Owner(R, "f"): тип-владелец и поле (параллельные списки) *)
		gives: A.Names;	(* явные Formal.Give(x) / Formal.Requires(Formal.Unique(x)): "P.x" *)
		takes*: A.Names;	(** выведенные и явные передачи: "P.x" — процедура P забирает параметр x (для ObvStubGen) *)
		ownMod: A.Module;	(* модуль текущего анализа владения *)
		ownPtr: A.Names;	(* параллельно ownT: "1" — тип-владелец указательный (призрачное происхождение слота) *)
		impTakes, impGives: A.Names;	(* владение импортных модулей (из .def): "L.P#i" — забирает параметр i; "L.F" — отдаёт результат *)
		ownTracked: A.Names;	(* отслеживаемые текущей процедуры (OwnProc) *)
		ownOrig: A.Names;	(* "x#k": в процедуре есть x := слот записи k (у x есть призрачное происхождение) *)
		stubDirs*: A.Names;	(** каталоги --stubs (ObvCli): политика владения импортных модулей из M.def; не сбрасывается Reset *)

	(* --- общее ---------------------------------------------------------- *)

	PROCEDURE Fail (IN msg: ARRAY OF CHAR; line, col: INTEGER);
	BEGIN
		IF err = NIL THEN err := ObvStr.New(msg); errLine := line; errCol := col END
	END Fail;

	PROCEDURE FailN (IN a: ARRAY OF CHAR; n: Str; IN b: ARRAY OF CHAR; line, col: INTEGER);
		VAR s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add(a); s.AddStr(n); s.Add(b); Fail(s.Done()^, line, col)
	END FailN;

	PROCEDURE Reset*;
	(** начало модуля *)
	BEGIN
		alias := NIL; err := NIL; errLine := 0; errCol := 0;
		removed := A.NewNames(); blocks := A.NewList(); lemmas := A.NewList(); fresh := 0; carried := A.NewList();
		specs := A.NewNames(); typeSpecs := A.NewNames();
		linTypes := A.NewNames(); ownT := A.NewNames(); ownF := A.NewNames(); gives := A.NewNames(); takes := A.NewNames();
		ownPtr := A.NewNames(); impTakes := A.NewNames(); impGives := A.NewNames()
	END Reset;

	PROCEDURE SetImports* (aliases, reals: A.Names);
	(** IMPORT [F :=] Formal: псевдоним *)
		VAR i: INTEGER;
	BEGIN
		alias := NIL;
		FOR i := 0 TO aliases.len - 1 DO IF reals.Get(i)^ = "Formal" THEN alias := aliases.Get(i) END END
	END SetImports;

	PROCEDURE Active* (): BOOLEAN;
	BEGIN
		RETURN alias # NIL
	END Active;

	PROCEDURE QName (IN name: ARRAY OF CHAR): Str;
		VAR s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.AddStr(alias); s.Char("."); s.Add(name); RETURN s.Done()
	END QName;

	PROCEDURE IsF (e: ANYPTR; IN name: ARRAY OF CHAR): BOOLEAN;
	(* e — имя Formal.name *)
	BEGIN
		RETURN (alias # NIL) & (e # NIL) & (e IS A.Ident) & (e(A.Ident).name^ = QName(name)^)
	END IsF;

	PROCEDURE IsFQual (e: ANYPTR): BOOLEAN;
	(* e — какое-нибудь Formal.x *)
		VAR n: Str; k: INTEGER;
	BEGIN
		IF (alias = NIL) OR (e = NIL) OR ~(e IS A.Ident) THEN RETURN FALSE END;
		n := e(A.Ident).name; k := ObvStr.Len(alias^);
		RETURN (ObvStr.Len(n^) > k + 1) & (ObvStr.Sub(n^, 0, k)^ = alias^) & (n[k] = ".")
	END IsFQual;

	PROCEDURE IsBlock* (s: ANYPTR): BOOLEAN;
	(** IF Formal.check THEN ... END без ELSIF/ELSE *)
	BEGIN
		RETURN (s # NIL) & (s IS A.If) & (s(A.If).branches.len = 1) & (s(A.If).elseBody.len = 0)
			& IsF(s(A.If).branches.Get(0)(A.IfBranch).cond, "check")
	END IsBlock;

	PROCEDURE BlockBody (s: ANYPTR): A.List;
	BEGIN
		RETURN s(A.If).branches.Get(0)(A.IfBranch).body
	END BlockBody;

	PROCEDURE CallOf (s: ANYPTR; OUT callee: A.Expr; OUT args: A.List): BOOLEAN;
	BEGIN
		callee := NIL; args := NIL;
		IF s IS A.CallStmt THEN callee := s(A.CallStmt).callee; args := s(A.CallStmt).args; RETURN TRUE END;
		RETURN FALSE
	END CallOf;

	PROCEDURE Arg (args: A.List; i: INTEGER): A.Expr;
	BEGIN
		RETURN args.Get(i)(A.Expr)
	END Arg;

	PROCEDURE NewNameS (IN prefix: ARRAY OF CHAR): Str;
		VAR s: ObvStr.Builder;
	BEGIN
		INC(fresh); s := ObvStr.NewBuilder(); s.Add(prefix); s.Int(fresh); RETURN s.Done()
	END NewNameS;

	(* --- печать выражений спецификаций ------------------------------------ *)

	PROCEDURE^ Text (e: A.Expr; b: ObvStr.Builder);

	PROCEDURE Text (e: A.Expr; b: ObvStr.Builder);
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		WITH e: A.IntLit DO
			IF e.value < 0 THEN b.Char("("); b.Int(e.value); b.Char(")") ELSE b.Int(e.value) END
		| e: A.BoolLit DO IF e.value THEN b.Add("TRUE") ELSE b.Add("FALSE") END
		| e: A.CharLit DO b.Char("0"); b.Hex(e.value, FALSE, 1); b.Char("X")
		| e: A.StrLit DO b.Char('"'); b.AddStr(e.value); b.Char('"')
		| e: A.RealLit DO b.AddStr(e.text)
		| e: A.Ident DO b.AddStr(e.name)
		| e: A.NilLit DO b.Add("NIL")
		| e: A.Field DO Text(e.base, b); b.Char("."); b.AddStr(e.name)
		| e: A.Index DO Text(e.base, b); b.Char("["); Text(e.index, b); b.Char("]")
		| e: A.TypeGuard DO Text(e.base, b); b.Char("("); b.AddStr(e.typeName); b.Char(")")
		| e: A.Deref DO Text(e.base, b); b.Char("^")
		| e: A.CallExpr DO
			Text(e.callee, b); b.Char("(");
			FOR i := 0 TO e.args.len - 1 DO IF i > 0 THEN b.Add(", ") END; Text(e.args.Get(i)(A.Expr), b) END;
			b.Char(")")
		| e: A.BinOp DO
			b.Char("("); Text(e.left, b); b.Char(" "); b.AddStr(e.op); b.Char(" "); Text(e.right, b); b.Char(")")
		| e: A.UnOp DO
			IF e.op^ = "$" THEN Text(e.operand, b); b.Char("$")
			ELSE b.Char("("); b.AddStr(e.op); b.Char("("); Text(e.operand, b); b.Add("))")
			END
		| e: A.QuantExpr DO
			b.Char("(");
			IF e.kind^ = "forall" THEN b.Add("FORALL ") ELSE b.Add("EXISTS ") END;
			FOR i := 0 TO e.vars.len - 1 DO IF i > 0 THEN b.Add(", ") END; b.AddStr(e.vars.Get(i)) END;
			b.Add(": "); Text(e.domain, b); b.Add(" -> "); Text(e.body, b); b.Char(")")
		| e: A.OldExpr DO b.Add("old("); Text(e.inner, b); b.Char(")")
		| e: A.ResultExpr DO b.Add("result")
		| e: A.SetLit DO
			b.Char("{");
			FOR i := 0 TO e.elements.len - 1 DO
				IF i > 0 THEN b.Add(", ") END;
				se := e.elements.Get(i)(A.SetElem); Text(se.first, b);
				IF se.last # NIL THEN b.Add(".."); Text(se.last, b) END
			END;
			b.Char("}")
		ELSE Fail("Formal: cannot print this expression in a contract", e.line, e.col)
		END
	END Text;

	PROCEDURE TypeText (t: A.TypeExpr; b: ObvStr.Builder);
		VAR i: INTEGER;
	BEGIN
		WITH t: A.NamedType DO b.AddStr(t.name)
		| t: A.ArrayType DO
			b.Add("ARRAY ");
			FOR i := 0 TO t.lengths.len - 1 DO
				IF t.lengths.Get(i) # NIL THEN IF i > 0 THEN b.Add(", ") END; Text(t.lengths.Get(i)(A.Expr), b); b.Char(" ") END
			END;
			b.Add("OF "); TypeText(t.elem, b)
		ELSE Fail("Formal: unsupported parameter type of a specification function or lemma", t.line, t.col)
		END
	END TypeText;

	(* --- типы-синонимы Formal.GInt / Formal.GBool --------------------------- *)

	PROCEDURE FixType (t: A.TypeExpr): A.TypeExpr;
		VAR n: A.NamedType;
	BEGIN
		IF t = NIL THEN RETURN NIL END;
		WITH t: A.NamedType DO
			IF IsFQual(A.NewIdent(t.name, 0, 0)) THEN
				NEW(n); A.SetPos(n, t.line, t.col);
				IF t.name^ = QName("GInt")^ THEN n.name := ObvStr.New("INTEGER")
				ELSIF t.name^ = QName("GBool")^ THEN n.name := ObvStr.New("BOOLEAN")
				ELSE FailN("Formal: unknown ghost type ", t.name, "", t.line, t.col); RETURN t
				END;
				RETURN n
			END;
			RETURN t
		| t: A.ArrayType DO t.elem := FixType(t.elem); RETURN t
		ELSE RETURN t
		END
	END FixType;

	PROCEDURE FixDecls (l: A.List);
		VAR i: INTEGER; x: ANYPTR;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			x := l.Get(i);
			IF x IS A.VarDecl THEN x(A.VarDecl).type := FixType(x(A.VarDecl).type)
			ELSIF x IS A.Param THEN x(A.Param).type := FixType(x(A.Param).type)
			END
		END
	END FixDecls;

	(* --- выражения контрактов --------------------------------------------- *)

	PROCEDURE NewCall (IN name: ARRAY OF CHAR; args: A.List; line, col: INTEGER): A.CallExpr;
		VAR c: A.CallExpr;
	BEGIN
		NEW(c); c.callee := A.NewIdent(ObvStr.New(name), line, col); c.args := args; A.SetPos(c, line, col);
		RETURN c
	END NewCall;

	PROCEDURE^ Conv (c: Ctx; e: A.Expr): A.Expr;

	PROCEDURE ArgTouch (e: A.Expr; n: Str): BOOLEAN;
	(* в e есть вызов с фактическим параметром — именем n (возможно, VAR) *)
		VAR i: INTEGER; x: A.Expr;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO
				x := e.args.Get(i)(A.Expr);
				IF (x IS A.Ident) & (x(A.Ident).name^ = n^) OR ArgTouch(x, n) THEN RETURN TRUE END
			END;
			RETURN ArgTouch(e.callee, n)
		| e: A.Field DO RETURN ArgTouch(e.base, n)
		| e: A.Index DO RETURN ArgTouch(e.base, n) OR ArgTouch(e.index, n)
		| e: A.Deref DO RETURN ArgTouch(e.base, n)
		| e: A.TypeGuard DO RETURN ArgTouch(e.base, n)
		| e: A.BinOp DO RETURN ArgTouch(e.left, n) OR ArgTouch(e.right, n)
		| e: A.UnOp DO RETURN ArgTouch(e.operand, n)
		ELSE RETURN FALSE
		END
	END ArgTouch;

	PROCEDURE Root (e: A.Expr): A.Expr;
	BEGIN
		LOOP
			IF e IS A.Field THEN e := e(A.Field).base
			ELSIF e IS A.Index THEN e := e(A.Index).base
			ELSIF e IS A.Deref THEN e := e(A.Deref).base
			ELSIF e IS A.TypeGuard THEN e := e(A.TypeGuard).base
			ELSE RETURN e
			END
		END
	END Root;

	PROCEDURE Touched (l: A.List; n: Str): BOOLEAN;
	(* оператор из l может изменить переменную n: присваивание, фактический параметр вызова, переменная FOR *)
		VAR i, j: INTEGER; s: ANYPTR; r: A.Expr;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i);
			IF IsBlock(s) THEN	(* блок Formal: призрачные локальные и вызовы Formal/лемм (параметры лемм — не VAR) *)
			ELSE
			WITH s: A.Assign DO
				r := Root(s.target);
				IF (r IS A.Ident) & (r(A.Ident).name^ = n^) OR ArgTouch(s.target, n) OR ArgTouch(s.value, n) THEN RETURN TRUE END
			| s: A.CallStmt DO
				FOR j := 0 TO s.args.len - 1 DO
					r := s.args.Get(j)(A.Expr);
					IF (Root(r) IS A.Ident) & (Root(r)(A.Ident).name^ = n^) OR ArgTouch(r, n) THEN RETURN TRUE END
				END
			| s: A.Assert DO IF ArgTouch(s.cond, n) THEN RETURN TRUE END
			| s: A.Return DO IF ArgTouch(s.value, n) THEN RETURN TRUE END
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO
					IF ArgTouch(s.branches.Get(j)(A.IfBranch).cond, n) OR Touched(s.branches.Get(j)(A.IfBranch).body, n) THEN RETURN TRUE END
				END;
				IF Touched(s.elseBody, n) THEN RETURN TRUE END
			| s: A.While DO IF ArgTouch(s.cond, n) OR Touched(s.body, n) THEN RETURN TRUE END
			| s: A.Repeat DO IF ArgTouch(s.cond, n) OR Touched(s.body, n) THEN RETURN TRUE END
			| s: A.For DO
				IF (s.var.name^ = n^) OR ArgTouch(s.start, n) OR ArgTouch(s.end, n) OR Touched(s.body, n) THEN RETURN TRUE END
			| s: A.Loop DO IF Touched(s.body, n) THEN RETURN TRUE END
			| s: A.Case DO
				IF ArgTouch(s.expr, n) OR Touched(s.elseBody, n) THEN RETURN TRUE END;
				FOR j := 0 TO s.branches.len - 1 DO IF Touched(s.branches.Get(j)(A.CaseBranch).body, n) THEN RETURN TRUE END END
			| s: A.With DO
				IF Touched(s.elseBody, n) THEN RETURN TRUE END;
				FOR j := 0 TO s.branches.len - 1 DO IF Touched(s.branches.Get(j)(A.WithBranch).body, n) THEN RETURN TRUE END END
			ELSE
			END
			END
		END;
		RETURN FALSE
	END Touched;

	PROCEDURE IdxOk (c: Ctx; e: A.Expr): BOOLEAN;
	(* индекс элемента снимка в постусловии одинаков до и после: универсальные переменные, литералы,
		неизменяемые параметры-значения (тогда old(a)[i] = old(a[i])) *)
		VAR i: INTEGER; prm: A.Param;
	BEGIN
		WITH e: A.Ident DO
			IF (c.univ.Index(e.name^) >= 0) OR (c.used.Index(e.name^) >= 0) THEN RETURN TRUE END;
			FOR i := 0 TO c.pr.params.len - 1 DO
				prm := c.pr.params.Get(i)(A.Param);
				IF prm.name^ = e.name^ THEN RETURN (~prm.byVar OR prm.inMode) & ~Touched(c.body, e.name) END
			END;
			RETURN FALSE
		| e: A.BinOp DO RETURN IdxOk(c, e.left) & IdxOk(c, e.right)
		| e: A.UnOp DO RETURN IdxOk(c, e.operand)
		ELSE RETURN (e IS A.IntLit) OR (e IS A.CharLit)
		END
	END IdxOk;

	PROCEDURE ConvList (c: Ctx; l: A.List): A.List;
		VAR r: A.List; i: INTEGER;
	BEGIN
		r := A.NewList(); FOR i := 0 TO l.len - 1 DO r.Add(Conv(c, l.Get(i)(A.Expr))) END; RETURN r
	END ConvList;

	PROCEDURE AddUsed (c: Ctx; n: Str);
	BEGIN
		IF c.used.Index(n^) < 0 THEN c.used.Add(n) END
	END AddUsed;

	PROCEDURE Conv (c: Ctx; e: A.Expr): A.Expr;
	(* копия e: вызовы Formal — синтаксис спецификаций; универсальные переменные — в c.used *)
		VAR x: A.Expr; f: A.Field; ix: A.Index; d: A.Deref; g: A.TypeGuard; ce: A.CallExpr; o: A.OldExpr;
			r: A.ResultExpr; q: A.QuantExpr; k: INTEGER; n: Str;
	BEGIN
		IF (e = NIL) OR (err # NIL) THEN RETURN e END;
		WITH e: A.Ident DO
			IF IsFQual(e) THEN FailN("Formal: ", e.name, " is not allowed here", e.line, e.col); RETURN e END;
			IF c.univ.Index(e.name^) >= 0 THEN AddUsed(c, e.name); RETURN e END;
			k := c.snapNames.Index(e.name^);
			IF c.contract & (k >= 0) THEN
				NEW(o); o.inner := Conv(c, c.snapVals.Get(k)(A.Expr)); A.SetPos(o, e.line, e.col); RETURN o
			END;
			RETURN e
		| e: A.Field DO
			NEW(f); f^ := e^; f.base := Conv(c, e.base);
			IF f.base IS A.OldExpr THEN	(* old(r).f — не выражение спецификаций; old(r.f) *)
				o := f.base(A.OldExpr); f.base := o.inner; o.inner := f; RETURN o
			END;
			RETURN f
		| e: A.Index DO
			NEW(ix); ix^ := e^; ix.base := Conv(c, e.base); ix.index := Conv(c, e.index);
			IF ix.base IS A.OldExpr THEN	(* old(a)[i] — не выражение спецификаций; old(a[i]), если i тот же до и после *)
				IF (c.body = NIL) OR ~IdxOk(c, ix.index) THEN
					Fail("Formal: an element of an array snapshot in a contract must be indexed by Formal.AnyInt variables, literals or unchanged value parameters", e.line, e.col);
					RETURN ix
				END;
				o := ix.base(A.OldExpr); ix.base := o.inner; o.inner := ix; RETURN o
			END;
			RETURN ix
		| e: A.Deref DO NEW(d); d^ := e^; d.base := Conv(c, e.base); RETURN d
		| e: A.TypeGuard DO NEW(g); g^ := e^; g.base := Conv(c, e.base); RETURN g
		| e: A.BinOp DO RETURN A.NewBinOp(e.op, Conv(c, e.left), Conv(c, e.right), e.line, e.col)
		| e: A.UnOp DO RETURN A.NewUnOp(e.op, Conv(c, e.operand), e.line, e.col)
		| e: A.QuantExpr DO NEW(q); q^ := e^; q.domain := Conv(c, e.domain); q.body := Conv(c, e.body); RETURN q
		| e: A.CallExpr DO
			IF IsF(e.callee, "Implies") & (e.args.len = 2) THEN
				RETURN A.NewBinOp(ObvStr.New("->"), Conv(c, Arg(e.args, 0)), Conv(c, Arg(e.args, 1)), e.line, e.col)
			ELSIF IsF(e.callee, "Disjoint") & (e.args.len = 2) THEN
				NEW(ce); ce^ := e^; ce.callee := A.NewIdent(ObvStr.New("DISJOINT"), e.callee.line, e.callee.col); ce.args := ConvList(c, e.args);
				RETURN ce
			ELSIF (IsF(e.callee, "ResultInt") OR IsF(e.callee, "ResultBool")) & (e.args.len = 0) THEN
				IF ~c.post THEN Fail("Formal: ResultInt/ResultBool are allowed only in Formal.Ensures", e.line, e.col) END;
				NEW(r); A.SetPos(r, e.line, e.col); RETURN r
			ELSIF (IsF(e.callee, "OldInt") OR IsF(e.callee, "OldBool")) & (e.args.len = 1) THEN
				IF ~c.post THEN Fail("Formal: OldInt/OldBool are allowed only in Formal.Ensures", e.line, e.col) END;
				NEW(o); o.inner := Conv(c, Arg(e.args, 0)); A.SetPos(o, e.line, e.col); RETURN o
			ELSIF IsF(e.callee, "AnyInt") & (e.args.len = 0) THEN
				n := NewNameS("fany"); AddUsed(c, n); RETURN A.NewIdent(n, e.line, e.col)
			ELSIF IsFQual(e.callee) THEN
				FailN("Formal: ", e.callee(A.Ident).name, " is not allowed in a contract expression", e.line, e.col); RETURN e
			END;
			NEW(ce); ce^ := e^; ce.callee := Conv(c, e.callee); ce.args := ConvList(c, e.args); RETURN ce
		ELSE RETURN e	(* литералы *)
		END
	END Conv;

	PROCEDURE Clause (c: Ctx; e: A.Expr; post, contract: BOOLEAN): A.Expr;
	(* предложение: универсальные переменные — FORALL над всем предложением *)
		VAR r: A.Expr; q: A.QuantExpr; t: A.BoolLit;
	BEGIN
		c.used := A.NewNames(); c.post := post; c.contract := contract;
		r := Conv(c, e);
		IF (err = NIL) & (c.used.len > 0) THEN
			NEW(q); q.kind := ObvStr.New("forall"); q.vars := c.used; A.SetPos(q, e.line, e.col);
			NEW(t); t.value := TRUE; A.SetPos(t, e.line, e.col); q.domain := t; q.body := r; r := q
		END;
		RETURN r
	END Clause;

	PROCEDURE ClauseText (IN kw: ARRAY OF CHAR; e: A.Expr): A.Annotation;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(kw); b.Add(": "); Text(e, b);
		RETURN A.NewAnnotation(b.Done(), e.line, e.col)
	END ClauseText;

	PROCEDURE Carry (proc: Str; IN kw: ARRAY OF CHAR; line: INTEGER): Carried;
		VAR r: Carried;
	BEGIN
		NEW(r); r.proc := proc; r.kw := ObvStr.New(kw); r.ann := A.NewList(); r.exprs := A.NewList(); r.params := A.NewNames(); r.modes := A.NewNames();
		r.line := line; carried.Add(r); RETURN r
	END Carry;

	PROCEDURE ContractClause (c: Ctx; IN kw: ARRAY OF CHAR; e: A.Expr; post: BOOLEAN; line: INTEGER);
	(* requires/ensures процедуры c.pr: аннотация и запись для ObvStubGen *)
		VAR r: Carried; x: A.Expr; an: A.Annotation;
	BEGIN
		x := Clause(c, e, post, TRUE); an := ClauseText(kw, x);
		c.pr.annotations.Add(an);
		r := Carry(c.pr.name, kw, line); r.ann.Add(an); r.exprs.Add(x)
	END ContractClause;

	PROCEDURE ModifiesClause (c: Ctx; callee: A.Expr; args: A.List; line, col: INTEGER);
	(* Formal.Modifies("g, p^.f") -> (*@ modifies: g, p^.f *); "" — пустая рамка *)
		VAR b: ObvStr.Builder; an: A.Annotation; r: Carried;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("modifies: ");
		IF Arg(args, 0) IS A.StrLit THEN b.AddStr(Arg(args, 0)(A.StrLit).value) ELSE b.Char(CHR(Arg(args, 0)(A.CharLit).value)) END;
		an := A.NewAnnotation(b.Done(), line, col);
		c.pr.annotations.Add(an);
		r := Carry(c.pr.name, "modifies", line); r.ann.Add(an)
	END ModifiesClause;

	(* --- подстановка (экземпляр леммы) --------------------------------------- *)

	PROCEDURE^ Subst (e: A.Expr; names: A.Names; vals: A.List): A.Expr;

	PROCEDURE Subst (e: A.Expr; names: A.Names; vals: A.List): A.Expr;
	(* копия e, имена names -> vals; связанные переменные кванторов переименовываются (без захвата) *)
		VAR f: A.Field; ix: A.Index; d: A.Deref; g: A.TypeGuard; ce: A.CallExpr; o: A.OldExpr; q: A.QuantExpr;
			k, i: INTEGER; nn: A.Names; nv: A.List; args: A.List; v: Str;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Ident DO
			k := names.Index(e.name^); IF k >= 0 THEN RETURN vals.Get(k)(A.Expr) END; RETURN e
		| e: A.Field DO NEW(f); f^ := e^; f.base := Subst(e.base, names, vals); RETURN f
		| e: A.Index DO NEW(ix); ix^ := e^; ix.base := Subst(e.base, names, vals); ix.index := Subst(e.index, names, vals); RETURN ix
		| e: A.Deref DO NEW(d); d^ := e^; d.base := Subst(e.base, names, vals); RETURN d
		| e: A.TypeGuard DO NEW(g); g^ := e^; g.base := Subst(e.base, names, vals); RETURN g
		| e: A.BinOp DO RETURN A.NewBinOp(e.op, Subst(e.left, names, vals), Subst(e.right, names, vals), e.line, e.col)
		| e: A.UnOp DO RETURN A.NewUnOp(e.op, Subst(e.operand, names, vals), e.line, e.col)
		| e: A.OldExpr DO NEW(o); o^ := e^; o.inner := Subst(e.inner, names, vals); RETURN o
		| e: A.QuantExpr DO
			nn := A.NewNames(); nv := A.NewList();
			FOR i := 0 TO names.len - 1 DO nn.Add(names.Get(i)); nv.Add(vals.Get(i)) END;
			NEW(q); q^ := e^; q.vars := A.NewNames();
			FOR i := 0 TO e.vars.len - 1 DO
				v := NewNameS("fq"); q.vars.Add(v);
				k := nn.Index(e.vars.Get(i)^);
				IF k >= 0 THEN nv.Set(k, A.NewIdent(v, e.line, e.col)) ELSE nn.Add(e.vars.Get(i)); nv.Add(A.NewIdent(v, e.line, e.col)) END
			END;
			q.domain := Subst(e.domain, nn, nv); q.body := Subst(e.body, nn, nv); RETURN q
		| e: A.CallExpr DO
			NEW(ce); ce^ := e^; ce.callee := Subst(e.callee, names, vals);
			args := A.NewList(); FOR i := 0 TO e.args.len - 1 DO args.Add(Subst(e.args.Get(i)(A.Expr), names, vals)) END;
			ce.args := args; RETURN ce
		ELSE RETURN e
		END
	END Subst;

	PROCEDURE FindLemma (callee: A.Expr): Lemma;
		VAR i: INTEGER; lm: Lemma;
	BEGIN
		IF ~(callee IS A.Ident) THEN RETURN NIL END;
		FOR i := 0 TO lemmas.len - 1 DO
			lm := lemmas.Get(i)(Lemma); IF lm.name^ = callee(A.Ident).name^ THEN RETURN lm END
		END;
		RETURN NIL
	END FindLemma;

	PROCEDURE Instance (c: Ctx; lm: Lemma; args: A.List; line, col: INTEGER; out: A.List);
	(* вызов леммы: гипотезы с фактическими параметрами — проверка (ASSERT), заключение — призрачный ASSERT,
		который верификатор предполагает (ObvVc); переменные x := Formal.AnyInt() вызывающего — FORALL *)
		VAR vals: A.List; i: INTEGER; s: A.Assert;

		PROCEDURE One (f: A.Expr; ghost: BOOLEAN);
		BEGIN
			NEW(s); s.cond := Clause(c, Subst(f, lm.params, vals), FALSE, FALSE); s.trap := NIL; s.tag := ObvStr.New("check");
			s.ghost := ghost; s.code := 0; A.SetPos(s, line, col); out.Add(s)
		END One;

	BEGIN
		IF args.len # lm.params.len THEN FailN("Formal: wrong number of arguments for lemma ", lm.name, "", line, col); RETURN END;
		vals := A.NewList(); FOR i := 0 TO args.len - 1 DO vals.Add(Arg(args, i)) END;
		IF lm.req # NIL THEN One(lm.req, FALSE) END;
		One(lm.ens, TRUE)
	END Instance;

	(* --- призрачные переменные ----------------------------------------------- *)

	PROCEDURE IsLocal (pr: A.ProcDecl; n: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO pr.vars.len - 1 DO IF pr.vars.Get(i)(A.VarDecl).name^ = n^ THEN RETURN TRUE END END;
		RETURN FALSE
	END IsLocal;

	PROCEDURE^ UsesIn (e: A.Expr; names: A.Names): Str;

	PROCEDURE UsesInList (l: A.List; names: A.Names): Str;
		VAR i: INTEGER; r: Str;
	BEGIN
		FOR i := 0 TO l.len - 1 DO r := UsesIn(l.Get(i)(A.Expr), names); IF r # NIL THEN RETURN r END END;
		RETURN NIL
	END UsesInList;

	PROCEDURE UsesIn (e: A.Expr; names: A.Names): Str;
		VAR r: Str;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Ident DO IF names.Index(e.name^) >= 0 THEN RETURN e.name END; RETURN NIL
		| e: A.Field DO RETURN UsesIn(e.base, names)
		| e: A.Index DO r := UsesIn(e.base, names); IF r = NIL THEN r := UsesIn(e.index, names) END; RETURN r
		| e: A.Deref DO RETURN UsesIn(e.base, names)
		| e: A.TypeGuard DO RETURN UsesIn(e.base, names)
		| e: A.BinOp DO r := UsesIn(e.left, names); IF r = NIL THEN r := UsesIn(e.right, names) END; RETURN r
		| e: A.UnOp DO RETURN UsesIn(e.operand, names)
		| e: A.CallExpr DO r := UsesIn(e.callee, names); IF r = NIL THEN r := UsesInList(e.args, names) END; RETURN r
		ELSE RETURN NIL
		END
	END UsesIn;

	PROCEDURE CollectGhosts (c: Ctx; l: A.List);
	(* цели присваиваний в блоках; x := Formal.AnyInt() — универсальные *)
		VAR i, j: INTEGER; s: ANYPTR; body: A.List; x: ANYPTR; a: A.Assign; n: Str; br: A.IfBranch;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i);
			IF IsBlock(s) THEN
				body := BlockBody(s);
				FOR j := 0 TO body.len - 1 DO
					x := body.Get(j);
					IF x IS A.Assign THEN
						a := x(A.Assign);
						IF ~(a.target IS A.Ident) OR ~IsLocal(c.pr, a.target(A.Ident).name) THEN
							Fail("Formal: ghost code may assign only local variables", a.line, a.col); RETURN
						END;
						n := a.target(A.Ident).name;
						IF (a.value IS A.CallExpr) & IsF(a.value(A.CallExpr).callee, "AnyInt") THEN
							IF c.univ.Index(n^) < 0 THEN c.univ.Add(n) END
						ELSIF c.ghosts.Index(n^) < 0 THEN c.ghosts.Add(n)
						END
					END
				END
			ELSE
				WITH s: A.If DO
					FOR j := 0 TO s.branches.len - 1 DO br := s.branches.Get(j)(A.IfBranch); CollectGhosts(c, br.body) END;
					CollectGhosts(c, s.elseBody)
				| s: A.While DO CollectGhosts(c, s.body)
				| s: A.Repeat DO CollectGhosts(c, s.body)
				| s: A.For DO CollectGhosts(c, s.body)
				| s: A.Case DO
					FOR j := 0 TO s.branches.len - 1 DO CollectGhosts(c, s.branches.Get(j)(A.CaseBranch).body) END;
					CollectGhosts(c, s.elseBody)
				| s: A.Loop DO CollectGhosts(c, s.body)
				| s: A.With DO
					FOR j := 0 TO s.branches.len - 1 DO CollectGhosts(c, s.branches.Get(j)(A.WithBranch).body) END;
					CollectGhosts(c, s.elseBody)
				ELSE
				END
			END
		END
	END CollectGhosts;

	PROCEDURE CheckCode (c: Ctx; l: A.List);
	(* код вне блоков не трогает призрачные и универсальные переменные *)
		VAR i, j: INTEGER; s: ANYPTR; r: Str; line, col: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			IF err # NIL THEN RETURN END;
			s := l.Get(i); r := NIL;
			IF ~IsBlock(s) THEN
				line := s(A.Node).line; col := s(A.Node).col;
				WITH s: A.Assign DO
					r := UsesIn(s.target, c.ghosts); IF r = NIL THEN r := UsesIn(s.value, c.ghosts) END;
					IF r = NIL THEN r := UsesIn(s.target, c.univ) END; IF r = NIL THEN r := UsesIn(s.value, c.univ) END
				| s: A.CallStmt DO
					r := UsesIn(s.callee, c.ghosts); IF r = NIL THEN r := UsesInList(s.args, c.ghosts) END;
					IF r = NIL THEN r := UsesInList(s.args, c.univ) END
				| s: A.Assert DO r := UsesIn(s.cond, c.ghosts); IF r = NIL THEN r := UsesIn(s.cond, c.univ) END
				| s: A.Return DO r := UsesIn(s.value, c.ghosts); IF r = NIL THEN r := UsesIn(s.value, c.univ) END
				| s: A.If DO
					FOR j := 0 TO s.branches.len - 1 DO
						IF r = NIL THEN r := UsesIn(s.branches.Get(j)(A.IfBranch).cond, c.ghosts) END;
						IF r = NIL THEN r := UsesIn(s.branches.Get(j)(A.IfBranch).cond, c.univ) END;
						CheckCode(c, s.branches.Get(j)(A.IfBranch).body)
					END;
					CheckCode(c, s.elseBody)
				| s: A.While DO
					r := UsesIn(s.cond, c.ghosts); IF r = NIL THEN r := UsesIn(s.cond, c.univ) END; CheckCode(c, s.body)
				| s: A.Repeat DO
					r := UsesIn(s.cond, c.ghosts); IF r = NIL THEN r := UsesIn(s.cond, c.univ) END; CheckCode(c, s.body)
				| s: A.For DO
					r := UsesIn(s.var, c.ghosts); IF r = NIL THEN r := UsesIn(s.start, c.ghosts) END;
					IF r = NIL THEN r := UsesIn(s.end, c.ghosts) END; CheckCode(c, s.body)
				| s: A.Case DO
					r := UsesIn(s.expr, c.ghosts);
					FOR j := 0 TO s.branches.len - 1 DO CheckCode(c, s.branches.Get(j)(A.CaseBranch).body) END;
					CheckCode(c, s.elseBody)
				| s: A.Loop DO CheckCode(c, s.body)
				| s: A.With DO
					FOR j := 0 TO s.branches.len - 1 DO CheckCode(c, s.branches.Get(j)(A.WithBranch).body) END;
					CheckCode(c, s.elseBody)
				ELSE
				END;
				IF r # NIL THEN FailN("Formal: ghost variable ", r, " is used by program code (outside IF Formal.check)", line, col) END
			END
		END
	END CheckCode;

	(* --- блоки в теле -------------------------------------------------------- *)

	PROCEDURE LoopAnn (s: A.Stmt): A.LoopAnnotation;
		VAR la: A.LoopAnnotation;
	BEGIN
		IF s IS A.While THEN la := s(A.While).loopAnnotation ELSE la := s(A.Repeat).loopAnnotation END;
		IF la = NIL THEN
			NEW(la); la.invariants := A.NewList(); la.variant := NIL; la.pureNoVariant := FALSE;
			IF s IS A.While THEN s(A.While).loopAnnotation := la ELSE s(A.Repeat).loopAnnotation := la END
		END;
		RETURN la
	END LoopAnn;

	PROCEDURE^ Body (c: Ctx; l: A.List; top: BOOLEAN; loop: A.Stmt): A.List;

	PROCEDURE IsParam (pr: A.ProcDecl; n: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO pr.params.len - 1 DO IF pr.params.Get(i)(A.Param).name^ = n^ THEN RETURN TRUE END END;
		RETURN FALSE
	END IsParam;

	PROCEDURE Dot (a, b: Str): Str;
		VAR s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.AddStr(a); s.Char("."); s.AddStr(b); RETURN s.Done()
	END Dot;

	PROCEDURE Block (c: Ctx; blk: ANYPTR; top, leading: BOOLEAN; loop: A.Stmt; out: A.List);
	(* содержимое блока: контракты — в процедуру/цикл, призрачный код — в out *)
		VAR body: A.List; j: INTEGER; x: ANYPTR; callee: A.Expr; args: A.List; e: A.Expr; la: A.LoopAnnotation;
			lm: Lemma; line, col: INTEGER; pk: A.Assert;
	BEGIN
		body := BlockBody(blk);
		FOR j := 0 TO body.len - 1 DO
			IF err # NIL THEN RETURN END;
			x := body.Get(j); line := x(A.Node).line; col := x(A.Node).col;
			IF CallOf(x, callee, args) THEN
				IF (IsF(callee, "Give") & (args.len = 1)) OR (IsF(callee, "Requires") & (args.len = 1)
					& (Arg(args, 0) IS A.CallExpr) & IsF(Arg(args, 0)(A.CallExpr).callee, "Unique")) THEN
					(* владение (13.10): процедура забирает параметр x — контракт для анализа владения (OwnProc) *)
					IF IsF(callee, "Requires") THEN args := Arg(args, 0)(A.CallExpr).args END;
					IF (args.len # 1) OR ~(Arg(args, 0) IS A.Ident) OR ~IsParam(c.pr, Arg(args, 0)(A.Ident).name) THEN
						Fail("Formal.Give/Formal.Unique expect a value parameter of the procedure", line, col); RETURN
					END;
					IF ~top THEN Fail("Formal.Give is allowed only at the top level of a procedure body", line, col); RETURN END;
					gives.Add(Dot(c.pr.name, Arg(args, 0)(A.Ident).name))
				ELSIF IsF(callee, "Fresh") & (args.len = 1) THEN	(* владение: только время выполнения (снять отметку Give) *)
				ELSIF IsF(callee, "Linear") OR IsF(callee, "Owner") THEN
					Fail("Formal.Linear/Formal.Owner are allowed only in the first IF Formal.check block of the module body (module policy)", line, col); RETURN
				ELSIF IsF(callee, "Requires") & (args.len = 1) THEN
					IF ~top THEN Fail("Formal.Requires is allowed only at the top level of a procedure body", line, col); RETURN END;
					ContractClause(c, "requires", Arg(args, 0), FALSE, line)
				ELSIF IsF(callee, "Ensures") & (args.len = 1) THEN
					IF ~top THEN Fail("Formal.Ensures is allowed only at the top level of a procedure body", line, col); RETURN END;
					ContractClause(c, "ensures", Arg(args, 0), TRUE, line)
				ELSIF IsF(callee, "Modifies") & (args.len = 1) THEN
					IF ~(Arg(args, 0) IS A.StrLit) & ~(Arg(args, 0) IS A.CharLit) THEN
						Fail('Formal.Modifies expects a string literal ("g, p^.f, HEAP")', line, col); RETURN
					END;
					IF ~top THEN Fail("Formal.Modifies is allowed only at the top level of a procedure body", line, col); RETURN END;
					ModifiesClause(c, callee, args, line, col)
				ELSIF IsF(callee, "Invariant") & (args.len = 1) THEN
					IF (loop = NIL) OR ~leading THEN
						Fail("Formal.Invariant is allowed only in a block at the beginning of a WHILE/REPEAT body", line, col); RETURN
					END;
					la := LoopAnn(loop); e := Clause(c, Arg(args, 0), FALSE, FALSE); la.invariants.Add(e)
				ELSIF IsF(callee, "Decreases") & (args.len = 1) & top & (loop = NIL) THEN
					(* мера рекурсии процедуры (TASK.md 13.9): (*@ decreases: e *); несколько — лексикографический кортеж.
						В заглушки не переносится: цикл вызовов не выходит за модуль (импорт ацикличен) *)
					c.pr.annotations.Add(ClauseText("decreases", Clause(c, Arg(args, 0), FALSE, TRUE)))
				ELSIF IsF(callee, "Decreases") & (args.len = 1) THEN
					IF (loop = NIL) OR ~leading THEN
						Fail("Formal.Decreases is allowed only at the top level of a procedure body, at the beginning of a WHILE/REPEAT body or in a Formal.Pure procedure", line, col);
						RETURN
					END;
					la := LoopAnn(loop);
					IF la.variant # NIL THEN Fail("Formal: a loop has more than one Formal.Decreases", line, col); RETURN END;
					la.variant := Clause(c, Arg(args, 0), FALSE, FALSE); la.variantLine := line; la.variantCol := col
				ELSIF (IsF(callee, "Unpack") OR IsF(callee, "Pack")) & (args.len = 1) THEN
					(* окно распаковки записи с инвариантом (13.5): призрачный ASSERT с меткой unpack/pack, cond — обозначение
						переменной (не условие); его разбирает ObvVc (ExecBlock/ExecStmt) *)
					IF ~(Arg(args, 0) IS A.Ident) THEN
						Fail("Formal.Unpack/Formal.Pack expect a variable name (a record variable with a type invariant)", line, col); RETURN
					END;
					NEW(pk); pk.cond := Arg(args, 0); pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, line, col);
					IF IsF(callee, "Unpack") THEN pk.tag := ObvStr.New("unpack") ELSE pk.tag := ObvStr.New("pack") END;
					out.Add(pk)
				ELSIF IsF(callee, "Contract") & (args.len = 0) & c.spec & top & leading THEN	(* метка процедуры-контракта *)
				ELSIF IsFQual(callee) THEN
					FailN("Formal: ", callee(A.Ident).name, " is not allowed here", line, col); RETURN
				ELSE
					lm := FindLemma(callee);
					IF lm = NIL THEN
						Fail("Formal: only Formal.* calls, lemma calls and ghost assignments are allowed in IF Formal.check", line, col);
						RETURN
					END;
					Instance(c, lm, args, line, col, out)
				END
			ELSIF x IS A.Assign THEN
				IF ~((x(A.Assign).value IS A.CallExpr) & IsF(x(A.Assign).value(A.CallExpr).callee, "AnyInt")) THEN
					c.used := A.NewNames(); c.post := FALSE; c.contract := FALSE;
					x(A.Assign).value := Conv(c, x(A.Assign).value);
					IF c.used.len > 0 THEN Fail("Formal: ghost code cannot read a Formal.AnyInt variable", line, col); RETURN END;
					out.Add(x)
				END
			ELSE
				Fail("Formal: only Formal.* calls, lemma calls and ghost assignments are allowed in IF Formal.check", line, col);
				RETURN
			END
		END
	END Block;

	PROCEDURE Snapshots (c: Ctx; l: A.List);
	(* ведущие блоки верхнего уровня: x := e (e без локальных) — снимок, в requires/ensures x — old(e) *)
		VAR i, j: INTEGER; body: A.List; x: ANYPTR; a: A.Assign; ok: BOOLEAN; locals: A.Names;
	BEGIN
		locals := A.NewNames();
		FOR i := 0 TO c.pr.vars.len - 1 DO locals.Add(c.pr.vars.Get(i)(A.VarDecl).name) END;
		i := 0; ok := TRUE;
		WHILE ok & (i < l.len) & IsBlock(l.Get(i)) DO
			body := BlockBody(l.Get(i));
			FOR j := 0 TO body.len - 1 DO
				x := body.Get(j);
				IF (x IS A.Assign) & (x(A.Assign).target IS A.Ident) THEN
					a := x(A.Assign);
					IF (c.univ.Index(a.target(A.Ident).name^) < 0) & (UsesIn(a.value, locals) = NIL)
						& (c.snapNames.Index(a.target(A.Ident).name^) < 0) THEN
						c.snapNames.Add(a.target(A.Ident).name); c.snapVals.Add(a.value)
					END
				END
			END;
			INC(i)
		END;
	END Snapshots;

	PROCEDURE AssignCount (l: A.List; n: Str): INTEGER;
	(* сколько присваиваний n в блоках *)
		VAR i, j, k: INTEGER; s: ANYPTR; body: A.List;
	BEGIN
		k := 0;
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i);
			IF IsBlock(s) THEN
				body := BlockBody(s);
				FOR j := 0 TO body.len - 1 DO
					IF (body.Get(j) IS A.Assign) & (body.Get(j)(A.Assign).target IS A.Ident)
						& (body.Get(j)(A.Assign).target(A.Ident).name^ = n^) THEN INC(k) END
				END
			ELSE
				WITH s: A.If DO
					FOR j := 0 TO s.branches.len - 1 DO INC(k, AssignCount(s.branches.Get(j)(A.IfBranch).body, n)) END;
					INC(k, AssignCount(s.elseBody, n))
				| s: A.While DO INC(k, AssignCount(s.body, n))
				| s: A.Repeat DO INC(k, AssignCount(s.body, n))
				| s: A.For DO INC(k, AssignCount(s.body, n))
				| s: A.Loop DO INC(k, AssignCount(s.body, n))
				| s: A.Case DO
					FOR j := 0 TO s.branches.len - 1 DO INC(k, AssignCount(s.branches.Get(j)(A.CaseBranch).body, n)) END;
					INC(k, AssignCount(s.elseBody, n))
				ELSE
				END
			END
		END;
		RETURN k
	END AssignCount;

	PROCEDURE Body (c: Ctx; l: A.List; top: BOOLEAN; loop: A.Stmt): A.List;
	(* новый список операторов: блоки разобраны, вложенные тела — рекурсивно *)
		VAR out: A.List; i, j: INTEGER; s: ANYPTR; leading: BOOLEAN; br: A.IfBranch;
	BEGIN
		out := A.NewList(); leading := TRUE;
		FOR i := 0 TO l.len - 1 DO
			IF err # NIL THEN RETURN l END;
			s := l.Get(i);
			IF IsBlock(s) THEN Block(c, s, top, leading, loop, out)
			ELSE
				leading := FALSE;
				WITH s: A.If DO
					FOR j := 0 TO s.branches.len - 1 DO br := s.branches.Get(j)(A.IfBranch); br.body := Body(c, br.body, FALSE, NIL) END;
					s.elseBody := Body(c, s.elseBody, FALSE, NIL)
				| s: A.While DO s.body := Body(c, s.body, FALSE, s)
				| s: A.Repeat DO s.body := Body(c, s.body, FALSE, s)
				| s: A.For DO s.body := Body(c, s.body, FALSE, NIL)
				| s: A.Loop DO s.body := Body(c, s.body, FALSE, NIL)
				| s: A.Case DO
					FOR j := 0 TO s.branches.len - 1 DO
						s.branches.Get(j)(A.CaseBranch).body := Body(c, s.branches.Get(j)(A.CaseBranch).body, FALSE, NIL)
					END;
					s.elseBody := Body(c, s.elseBody, FALSE, NIL)
				| s: A.With DO
					FOR j := 0 TO s.branches.len - 1 DO
						s.branches.Get(j)(A.WithBranch).body := Body(c, s.branches.Get(j)(A.WithBranch).body, FALSE, NIL)
					END;
					s.elseBody := Body(c, s.elseBody, FALSE, NIL)
				ELSE
				END;
				out.Add(s)
			END
		END;
		RETURN out
	END Body;

	(* --- функции спецификаций и леммы ---------------------------------------- *)

	PROCEDURE Marker (body: A.List; IN name: ARRAY OF CHAR): BOOLEAN;
	(* первый оператор — блок с Formal.name *)
		VAR b: A.List; j: INTEGER; callee: A.Expr; args: A.List;
	BEGIN
		IF (body.len = 0) OR ~IsBlock(body.Get(0)) THEN RETURN FALSE END;
		b := BlockBody(body.Get(0));
		FOR j := 0 TO b.len - 1 DO IF CallOf(b.Get(j), callee, args) & IsF(callee, name) THEN RETURN TRUE END END;
		RETURN FALSE
	END Marker;

	PROCEDURE Signature (pr: A.ProcDecl; b: ObvStr.Builder; types: BOOLEAN);
	(* Name(p1: T1; p2: T2) или Name(p1, p2) *)
		VAR i: INTEGER; prm: A.Param;
	BEGIN
		b.AddStr(pr.name); b.Char("(");
		FOR i := 0 TO pr.params.len - 1 DO
			prm := pr.params.Get(i)(A.Param);
			IF i > 0 THEN IF types THEN b.Add("; ") ELSE b.Add(", ") END END;
			IF prm.byVar THEN FailN("Formal: VAR parameter ", prm.name, " in a specification function or lemma", prm.line, prm.col) END;
			b.AddStr(prm.name);
			IF types THEN b.Add(": "); TypeText(prm.type, b) END
		END;
		b.Char(")")
	END Signature;

	PROCEDURE ITE (cond, a, b: A.Expr): A.Expr;
		VAR args: A.List;
	BEGIN
		args := A.NewList(); args.Add(cond); args.Add(a); args.Add(b);
		RETURN NewCall("ITE", args, cond.line, cond.col)
	END ITE;

	PROCEDURE Rest (l: A.List; from: INTEGER; tail: A.List): A.List;
	(* l[from..] ++ tail *)
		VAR r: A.List; i: INTEGER;
	BEGIN
		r := A.NewList(); FOR i := from TO l.len - 1 DO r.Add(l.Get(i)) END;
		IF tail # NIL THEN r.AddAll(tail) END;
		RETURN r
	END Rest;

	PROCEDURE PureExpr (c: Ctx; l: A.List; line, col: INTEGER): A.Expr;
	(* тело из IF/ELSIF/ELSE и RETURN как выражение ITE *)
		VAR s: ANYPTR; i: INTEGER; br: A.IfBranch; r, e: A.Expr; tail: A.List;
	BEGIN
		IF err # NIL THEN RETURN NIL END;
		i := 0; WHILE (i < l.len) & IsBlock(l.Get(i)) DO INC(i) END;
		IF i >= l.len THEN Fail("Formal.Pure: a path through the body has no RETURN", line, col); RETURN NIL END;
		s := l.Get(i);
		WITH s: A.Return DO
			IF i + 1 < l.len THEN Fail("Formal.Pure: statements after RETURN", s.line, s.col); RETURN NIL END;
			RETURN Clause(c, s.value, FALSE, FALSE)
		| s: A.If DO
			tail := Rest(l, i + 1, NIL);
			IF s.elseBody.len > 0 THEN r := PureExpr(c, Rest(s.elseBody, 0, tail), s.line, s.col)
			ELSE r := PureExpr(c, tail, s.line, s.col)
			END;
			FOR i := s.branches.len - 1 TO 0 BY -1 DO
				br := s.branches.Get(i)(A.IfBranch);
				e := PureExpr(c, Rest(br.body, 0, tail), s.line, s.col);
				IF err = NIL THEN r := ITE(Clause(c, br.cond, FALSE, FALSE), e, r) END
			END;
			RETURN r
		ELSE
			Fail("Formal.Pure: the body may contain only IF/ELSIF/ELSE and RETURN (no loops, no assignments)", s(A.Node).line, s(A.Node).col);
			RETURN NIL
		END
	END PureExpr;

	PROCEDURE PureProc (c: Ctx; pr: A.ProcDecl; body: A.List);
		VAR b: ObvStr.Builder; blk: A.List; j: INTEGER; callee: A.Expr; args: A.List; meas, def: A.Expr; line: INTEGER;
			r: Carried;
	BEGIN
		line := pr.line;
		IF pr.returnType = NIL THEN Fail("Formal.Pure: a specification function must return INTEGER or BOOLEAN", pr.line, pr.col); RETURN END;
		IF pr.vars.len > 0 THEN Fail("Formal.Pure: a specification function has no local variables", pr.line, pr.col); RETURN END;
		meas := NIL; blk := BlockBody(body.Get(0));
		FOR j := 0 TO blk.len - 1 DO
			IF CallOf(blk.Get(j), callee, args) & IsF(callee, "Decreases") & (args.len = 1) THEN meas := Clause(c, Arg(args, 0), FALSE, FALSE)
			ELSIF CallOf(blk.Get(j), callee, args) & IsF(callee, "Pure") THEN
			ELSE Fail("Formal.Pure: the leading block may contain only Formal.Pure and Formal.Decreases", blk.Get(j)(A.Node).line, blk.Get(j)(A.Node).col); RETURN
			END
		END;
		def := PureExpr(c, Rest(body, 1, NIL), pr.line, pr.col); IF err # NIL THEN RETURN END;
		r := Carry(pr.name, "pure", line); r.exprs.Add(def); IF meas # NIL THEN r.exprs.Add(meas) END;
		FOR j := 0 TO pr.params.len - 1 DO r.params.Add(pr.params.Get(j)(A.Param).name) END;
		b := ObvStr.NewBuilder(); b.Add("function: "); Signature(pr, b, TRUE); b.Add(": "); TypeText(pr.returnType, b);
		blocks.Add(A.NewAnnotation(b.Done(), line, 1)); r.ann.Add(blocks.Get(blocks.len - 1));
		b := ObvStr.NewBuilder(); b.Add("definition: "); Signature(pr, b, FALSE); b.Add(" = "); Text(def, b);
		blocks.Add(A.NewAnnotation(b.Done(), line, 1)); r.ann.Add(blocks.Get(blocks.len - 1));
		IF meas # NIL THEN
			b := ObvStr.NewBuilder(); b.Add("measure: "); Signature(pr, b, FALSE); b.Add(" = "); Text(meas, b);
			blocks.Add(A.NewAnnotation(b.Done(), line, 1)); r.ann.Add(blocks.Get(blocks.len - 1))
		END;
		removed.Add(pr.name)
	END PureProc;

	PROCEDURE Conj (l: A.List): A.Expr;
		VAR r: A.Expr; i: INTEGER;
	BEGIN
		r := l.Get(0)(A.Expr);
		FOR i := 1 TO l.len - 1 DO r := A.NewBinOp(ObvStr.New("&"), r, l.Get(i)(A.Expr), r.line, r.col) END;
		RETURN r
	END Conj;

	PROCEDURE LemmaProc (c: Ctx; pr: A.ProcDecl; body: A.List);
		VAR b, lean: ObvStr.Builder; blk, req, ens: A.List; j: INTEGER; x: ANYPTR; callee: A.Expr; args: A.List;
			f: A.Expr; lm: Lemma; i: INTEGER;
	BEGIN
		IF pr.returnType # NIL THEN Fail("Formal.Lemma: a lemma is a proper procedure", pr.line, pr.col); RETURN END;
		IF body.len # 1 THEN Fail("Formal.Lemma: the body of a lemma is one IF Formal.check block", pr.line, pr.col); RETURN END;
		req := A.NewList(); ens := A.NewList(); lean := ObvStr.NewBuilder();
		blk := BlockBody(body.Get(0));
		FOR j := 0 TO blk.len - 1 DO
			x := blk.Get(j);
			IF x IS A.Assign THEN	(* x := Formal.AnyInt() — связывание *)
			ELSIF CallOf(x, callee, args) & IsF(callee, "Requires") & (args.len = 1) THEN req.Add(Clause(c, Arg(args, 0), FALSE, FALSE))
			ELSIF CallOf(x, callee, args) & IsF(callee, "Ensures") & (args.len = 1) THEN ens.Add(Clause(c, Arg(args, 0), FALSE, FALSE))
			ELSIF CallOf(x, callee, args) & IsF(callee, "Lean") & (args.len = 1) & (Arg(args, 0) IS A.StrLit) THEN
				lean.AddStr(Arg(args, 0)(A.StrLit).value)
			ELSIF CallOf(x, callee, args) & IsF(callee, "Lemma") THEN
			ELSE Fail("Formal.Lemma: a lemma block may contain only Formal.Lemma, Requires, Ensures, Lean and x := Formal.AnyInt()",
					x(A.Node).line, x(A.Node).col); RETURN
			END
		END;
		IF err # NIL THEN RETURN END;
		IF ens.len = 0 THEN Fail("Formal.Lemma: a lemma needs Formal.Ensures", pr.line, pr.col); RETURN END;
		f := Conj(ens); IF req.len > 0 THEN f := A.NewBinOp(ObvStr.New("->"), Conj(req), f, f.line, f.col) END;
		b := ObvStr.NewBuilder(); b.Add("lemma: "); Signature(pr, b, TRUE); b.Add(": "); Text(f, b);
		blocks.Add(A.NewAnnotation(b.Done(), pr.line, 1));
		IF lean.len > 0 THEN
			b := ObvStr.NewBuilder(); b.Add("lean: "); b.AddStr(pr.name); b.Add(": "); b.AddStr(lean.Done());
			blocks.Add(A.NewAnnotation(b.Done(), pr.line, 1))
		END;
		NEW(lm); lm.name := pr.name; lm.ens := Conj(ens); lm.req := NIL; IF req.len > 0 THEN lm.req := Conj(req) END;
		lm.params := A.NewNames();
		FOR i := 0 TO pr.params.len - 1 DO lm.params.Add(pr.params.Get(i)(A.Param).name) END;
		lemmas.Add(lm);
		removed.Add(pr.name)
	END LemmaProc;

	(* --- вход ---------------------------------------------------------------- *)

	PROCEDURE Proc* (pr: A.ProcDecl; VAR body: A.List; top: BOOLEAN);
	(** до ObvCpLower: блоки Formal в теле процедуры; top — процедура уровня модуля *)
		VAR c: Ctx; i, k: INTEGER; r: Carried; prm: A.Param;
	BEGIN
		IF (alias = NIL) OR (err # NIL) THEN RETURN END;
		FixDecls(pr.params); FixDecls(pr.vars);
		NEW(c); c.pr := pr; c.univ := A.NewNames(); c.ghosts := A.NewNames(); c.snapNames := A.NewNames();
		c.snapVals := A.NewList(); c.used := A.NewNames(); c.body := body;
		IF Marker(body, "Contract") THEN
			IF ~top THEN Fail("Formal.Contract: a contract procedure must be declared at module level", pr.line, pr.col); RETURN END;
			k := ObvStr.Len(pr.name^);
			IF (k <= 9) OR (ObvStr.Sub(pr.name^, k - 9, 9)^ # "_Contract") THEN
				Fail("Formal.Contract: the name of a contract procedure is X_Contract, where X is a procedure type or a method T_M", pr.line, pr.col);
				RETURN
			END;
			c.spec := TRUE; specs.Add(pr.name)
		END;
		IF Marker(body, "Pure") OR Marker(body, "Lemma") THEN
			IF ~top THEN Fail("Formal: specification functions and lemmas must be declared at module level", pr.line, pr.col); RETURN END;
			IF Marker(body, "Lemma") THEN CollectGhosts(c, body) END;
			IF Marker(body, "Pure") THEN PureProc(c, pr, body) ELSE LemmaProc(c, pr, body) END;
			RETURN
		END;
		CollectGhosts(c, body); IF err # NIL THEN RETURN END;
		CheckCode(c, body); IF err # NIL THEN RETURN END;
		Snapshots(c, body);
		FOR i := 0 TO c.snapNames.len - 1 DO	(* снимок, который переприсваивается, — не снимок *)
			IF AssignCount(body, c.snapNames.Get(i)) # 1 THEN c.snapNames.Set(i, ObvStr.New(" ")) END
		END;
		body := Body(c, body, TRUE, NIL);
		IF top THEN	(* предложения процедуры (и процедуры-контракта): параметры для ObvStubGen.SpecClauses *)
			FOR i := 0 TO carried.len - 1 DO
				r := carried.Get(i)(Carried);
				IF r.proc^ = pr.name^ THEN
					r.modes := A.NewNames();
					FOR k := 0 TO pr.params.len - 1 DO
						prm := pr.params.Get(k)(A.Param); r.params.Add(prm.name);
						IF prm.byVar THEN r.modes.Add(ObvStr.New("VAR")) ELSIF prm.inMode THEN r.modes.Add(ObvStr.New("IN"))
						ELSE r.modes.Add(ObvStr.New(""))
						END
					END
				END
			END
		END
	END Proc;

	(* --- владение в духе Rust (TASK.md 13.10, formal-module.md раздел 15) ----------------------------------
		Политика модуля — первый блок IF Formal.check в BEGIN: Formal.Linear("T") (T — указательный тип: у объекта
		одна владеющая ссылка), Formal.Owner("R", "f") (R владеет тем, что в поле f, в т. ч. массиве указателей).
		Кодирование (OwnProc): у каждой локальной и параметра-значения x линейного типа — призрачные BOOLEAN
		x__live (ссылка жива: не перемещена и не отдана) и x__mov (ссылка владеющая: её можно переместить; FALSE —
		заём из поля владельца). Перемещение — x__live := FALSE; использование — призрачный ASSERT(x__live) с меткой
		"ownership: ..." (ObvVc: обязательство с этой меткой); недопустимое хранение (вне владельца, алиас в поле
		владельца) — ASSERT(FALSE) с меткой: FAIL, если точка достижима. Путевую чувствительность даёт VC. Вывод
		«забирает / одалживает» (Takes) — неподвижная точка по процедурам модуля. *)

	PROCEDURE FindVar (l: A.List; n: Str): A.VarDecl;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO IF l.Get(i)(A.VarDecl).name^ = n^ THEN RETURN l.Get(i)(A.VarDecl) END END;
		RETURN NIL
	END FindVar;

	PROCEDURE FindPar (pr: A.ProcDecl; n: Str): A.Param;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO pr.params.len - 1 DO IF pr.params.Get(i)(A.Param).name^ = n^ THEN RETURN pr.params.Get(i)(A.Param) END END;
		RETURN NIL
	END FindPar;

	PROCEDURE ParIdx (pr: A.ProcDecl; n: Str): INTEGER;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO pr.params.len - 1 DO IF pr.params.Get(i)(A.Param).name^ = n^ THEN RETURN i END END;
		RETURN -1
	END ParIdx;

	PROCEDURE TName (t: A.TypeExpr): Str;
	BEGIN
		IF (t # NIL) & (t IS A.NamedType) THEN RETURN t(A.NamedType).name END;
		RETURN NIL
	END TName;

	PROCEDURE DeclType (pr: A.ProcDecl; n: Str; OUT kind: INTEGER): Str;
	(* тип имени n: kind 1 — локальная, 2 — параметр-значение, 3 — VAR/IN-параметр, 4 — глобальная, 0 — нет *)
		VAR v: A.VarDecl; p: A.Param;
	BEGIN
		kind := 0;
		IF pr # NIL THEN
			p := FindPar(pr, n);
			IF p # NIL THEN IF p.byVar OR p.inMode THEN kind := 3 ELSE kind := 2 END; RETURN TName(p.type) END;
			v := FindVar(pr.vars, n); IF v # NIL THEN kind := 1; RETURN TName(v.type) END
		END;
		v := FindVar(ownMod.vars, n); IF v # NIL THEN kind := 4; RETURN TName(v.type) END;
		RETURN NIL
	END DeclType;

	PROCEDURE IsLin (t: Str): BOOLEAN;
	BEGIN
		RETURN (t # NIL) & (linTypes.Index(t^) >= 0)
	END IsLin;

	PROCEDURE Tracked (pr: A.ProcDecl; n: Str): BOOLEAN;
	(* локальная или параметр-значение линейного типа *)
		VAR k: INTEGER; t: Str;
	BEGIN
		t := DeclType(pr, n, k); RETURN ((k = 1) OR (k = 2)) & IsLin(t)
	END Tracked;

	PROCEDURE OwnerField (pr: A.ProcDecl; e: A.Expr; OUT label: Str): BOOLEAN;
	(* e — r.f или r.f[i] (r^.f ...), r — переменная типа-владельца R, f — его поле владения *)
		VAR b: A.Expr; t: Str; k, i: INTEGER;
	BEGIN
		label := NIL; b := e;
		WHILE b IS A.Index DO b := b(A.Index).base END;
		IF ~(b IS A.Field) THEN RETURN FALSE END;
		t := NIL; e := b(A.Field).base; IF e IS A.Deref THEN e := e(A.Deref).base END;
		IF e IS A.Ident THEN t := DeclType(pr, e(A.Ident).name, k) END;
		IF t = NIL THEN RETURN FALSE END;
		FOR i := 0 TO ownT.len - 1 DO
			IF (ownT.Get(i)^ = t^) & (ownF.Get(i)^ = b(A.Field).name^) THEN label := Dot(t, b(A.Field).name); RETURN TRUE END
		END;
		RETURN FALSE
	END OwnerField;

	PROCEDURE ProcOf (pr: A.ProcDecl; callee: A.Expr; OUT recv: A.Expr): A.ProcDecl;
	(* процедура модуля для вызова: P(...) или b.M(...) (метод T_M, T — объявленный тип b) *)
		VAR i, k: INTEGER; n, t: Str; s: ObvStr.Builder; b: A.Expr;
	BEGIN
		recv := NIL; n := NIL;
		IF callee IS A.Ident THEN n := callee(A.Ident).name
		ELSIF callee IS A.Field THEN
			b := callee(A.Field).base; IF b IS A.Deref THEN b := b(A.Deref).base END;
			IF b IS A.Ident THEN
				t := DeclType(pr, b(A.Ident).name, k);
				IF t # NIL THEN
					s := ObvStr.NewBuilder(); s.AddStr(t); s.Char("_"); s.AddStr(callee(A.Field).name); n := s.Done(); recv := b
				END
			END
		END;
		IF n = NIL THEN RETURN NIL END;
		FOR i := 0 TO ownMod.procs.len - 1 DO
			IF ownMod.procs.Get(i)(A.ProcDecl).name^ = n^ THEN RETURN ownMod.procs.Get(i)(A.ProcDecl) END
		END;
		RETURN NIL
	END ProcOf;

	PROCEDURE Takes (callee: A.ProcDecl; i: INTEGER): BOOLEAN;
	BEGIN
		RETURN (callee # NIL) & (i < callee.params.len) & (takes.Index(Dot(callee.name, callee.params.Get(i)(A.Param).name)^) >= 0)
	END Takes;

	PROCEDURE HasDot (n: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (n[i] # 0X) & (n[i] # ".") DO INC(i) END; RETURN n[i] = "."
	END HasDot;

	PROCEDURE IsAlias (n: Str): BOOLEAN;
	BEGIN
		RETURN (ownMod.importAliases # NIL) & (ownMod.importAliases.Index(n^) >= 0)
	END IsAlias;

	PROCEDURE Callee (pr: A.ProcDecl; callee: A.Expr; OUT pd: A.ProcDecl; OUT off: INTEGER): Str;
	(* вызываемая: процедура модуля (pd) или импортная "L.P" / метод "L.T_M" (pd = NIL, политика из .def); off = 1 —
		приёмник — первый параметр *)
		VAR r, b: A.Expr; t: Str; k: INTEGER; s: ObvStr.Builder;
	BEGIN
		pd := ProcOf(pr, callee, r); off := 0; IF r # NIL THEN off := 1 END;
		IF pd # NIL THEN RETURN pd.name END;
		IF (callee IS A.Ident) & HasDot(callee(A.Ident).name) THEN RETURN callee(A.Ident).name
		ELSIF callee IS A.Field THEN
			b := callee(A.Field).base;
			IF (b IS A.Ident) & IsAlias(b(A.Ident).name) THEN off := 0; RETURN Dot(b(A.Ident).name, callee(A.Field).name) END;
			IF b IS A.Deref THEN b := b(A.Deref).base END;
			IF b IS A.Ident THEN
				t := DeclType(pr, b(A.Ident).name, k);
				IF (t # NIL) & HasDot(t) THEN
					s := ObvStr.NewBuilder(); s.AddStr(t); s.Char("_"); s.AddStr(callee(A.Field).name); off := 1; RETURN s.Done()
				END
			END
		END;
		RETURN NIL
	END Callee;

	PROCEDURE TakesC (pd: A.ProcDecl; n: Str; i: INTEGER): BOOLEAN;
		VAR s: ObvStr.Builder;
	BEGIN
		IF pd # NIL THEN RETURN Takes(pd, i) END;
		IF n = NIL THEN RETURN FALSE END;
		s := ObvStr.NewBuilder(); s.AddStr(n); s.Char("#"); s.Int(i); RETURN impTakes.Index(s.Done()^) >= 0
	END TakesC;

	PROCEDURE GivesC (pd: A.ProcDecl; n: Str): BOOLEAN;
	(* результат вызываемой — новая владеющая ссылка (функция с линейным результатом) *)
	BEGIN
		IF pd # NIL THEN RETURN IsLin(TName(pd.returnType)) END;
		RETURN (n # NIL) & (impGives.Index(n^) >= 0)
	END GivesC;

	PROCEDURE HasCall (pr: A.ProcDecl; e: A.Expr): BOOLEAN;
	(* e содержит вызов процедуры (не встроенной): она может менять кучу и слоты владельцев *)
		VAR i, k: INTEGER; r: A.Expr; t: Str;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.CallExpr DO
			IF e.callee IS A.Ident THEN
				t := DeclType(pr, e.callee(A.Ident).name, k);
				IF (ProcOf(pr, e.callee, r) # NIL) OR (k # 0) OR HasDot(e.callee(A.Ident).name) THEN RETURN TRUE END
			ELSE RETURN TRUE
			END;
			FOR i := 0 TO e.args.len - 1 DO IF HasCall(pr, e.args.Get(i)(A.Expr)) THEN RETURN TRUE END END
		| e: A.BinOp DO RETURN HasCall(pr, e.left) OR HasCall(pr, e.right)
		| e: A.UnOp DO RETURN HasCall(pr, e.operand)
		| e: A.Field DO RETURN HasCall(pr, e.base)
		| e: A.Index DO RETURN HasCall(pr, e.base) OR HasCall(pr, e.index)
		| e: A.Deref DO RETURN HasCall(pr, e.base)
		| e: A.TypeGuard DO RETURN HasCall(pr, e.base)
		ELSE
		END;
		RETURN FALSE
	END HasCall;

	PROCEDURE ValKind (pr: A.ProcDecl; e: A.Expr): INTEGER;
	(* 1 — отслеживаемая x, 2 — заём (поле владельца, глобальная линейного типа), 3 — вызов, 4 — NIL, 0 — иное *)
		VAR k, off: INTEGER; t, lbl, n: Str; pd: A.ProcDecl;
	BEGIN
		IF e IS A.NilLit THEN RETURN 4
		ELSIF e IS A.Ident THEN
			IF Tracked(pr, e(A.Ident).name) THEN RETURN 1 END;
			t := DeclType(pr, e(A.Ident).name, k); IF (k >= 3) & IsLin(t) THEN RETURN 2 END
		ELSIF OwnerField(pr, e, lbl) THEN RETURN 2
		ELSIF e IS A.CallExpr THEN
			n := Callee(pr, e(A.CallExpr).callee, pd, off); IF GivesC(pd, n) THEN RETURN 3 END
		END;
		RETURN 0
	END ValKind;

	(* вывод: параметр x процедуры pr забирается *)

	PROCEDURE^ MovesL (pr: A.ProcDecl; l: A.List; x: Str): BOOLEAN;

	PROCEDURE IsX (e: A.Expr; x: Str): BOOLEAN;
	BEGIN
		RETURN (e # NIL) & (e IS A.Ident) & (e(A.Ident).name^ = x^)
	END IsX;

	PROCEDURE MovesE (pr: A.ProcDecl; e: A.Expr; x: Str): BOOLEAN;
		VAR i, off: INTEGER; pd: A.ProcDecl; n: Str;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.CallExpr DO
			n := Callee(pr, e.callee, pd, off);
			FOR i := 0 TO e.args.len - 1 DO
				IF IsX(e.args.Get(i)(A.Expr), x) & TakesC(pd, n, i + off) THEN RETURN TRUE END;
				IF MovesE(pr, e.args.Get(i)(A.Expr), x) THEN RETURN TRUE END
			END
		| e: A.BinOp DO RETURN MovesE(pr, e.left, x) OR MovesE(pr, e.right, x)
		| e: A.UnOp DO RETURN MovesE(pr, e.operand, x)
		ELSE
		END;
		RETURN FALSE
	END MovesE;

	PROCEDURE MovesS (pr: A.ProcDecl; s: ANYPTR; x: Str): BOOLEAN;
		VAR i, k: INTEGER; lbl, t: Str; ce: A.CallExpr;
	BEGIN
		WITH s: A.Assign DO
			IF IsX(s.value, x) THEN
				IF OwnerField(pr, s.target, lbl) THEN RETURN TRUE END;
				IF s.target IS A.Ident THEN
					t := DeclType(pr, s.target(A.Ident).name, k);
					IF ((k = 1) OR (k = 2) OR (k = 3)) & IsLin(t) & ~IsX(s.target, x) THEN RETURN TRUE END
				END
			END;
			RETURN MovesE(pr, s.value, x)
		| s: A.CallStmt DO NEW(ce); ce.callee := s.callee; ce.args := s.args; RETURN MovesE(pr, ce, x)
		| s: A.Return DO RETURN IsX(s.value, x) OR MovesE(pr, s.value, x)
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO IF MovesL(pr, s.branches.Get(i)(A.IfBranch).body, x) THEN RETURN TRUE END END;
			RETURN MovesL(pr, s.elseBody, x)
		| s: A.While DO RETURN MovesL(pr, s.body, x)
		| s: A.Repeat DO RETURN MovesL(pr, s.body, x)
		| s: A.For DO RETURN MovesL(pr, s.body, x)
		| s: A.Case DO
			FOR i := 0 TO s.branches.len - 1 DO IF MovesL(pr, s.branches.Get(i)(A.CaseBranch).body, x) THEN RETURN TRUE END END;
			RETURN MovesL(pr, s.elseBody, x)
		ELSE
		END;
		RETURN FALSE
	END MovesS;

	PROCEDURE MovesL (pr: A.ProcDecl; l: A.List; x: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO IF MovesS(pr, l.Get(i), x) THEN RETURN TRUE END END;
		RETURN FALSE
	END MovesL;

	PROCEDURE InferTakes (m: A.Module);
		VAR i, k: INTEGER; pd: A.ProcDecl; prm: A.Param; changed: BOOLEAN; key: Str;
	BEGIN
		takes := A.NewNames();
		FOR i := 0 TO gives.len - 1 DO takes.Add(gives.Get(i)) END;
		REPEAT
			changed := FALSE;
			FOR i := 0 TO m.procs.len - 1 DO
				pd := m.procs.Get(i)(A.ProcDecl);
				FOR k := 0 TO pd.params.len - 1 DO
					prm := pd.params.Get(k)(A.Param); key := Dot(pd.name, prm.name);
					IF ~prm.byVar & ~prm.inMode & IsLin(TName(prm.type)) & (takes.Index(key^) < 0) & MovesL(pd, pd.body, prm.name) THEN
						takes.Add(key); changed := TRUE
					END
				END
			END
		UNTIL ~changed
	END InferTakes;

	(* инструментирование *)

	PROCEDURE Suf (x: Str; IN suf: ARRAY OF CHAR): Str;
		VAR s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.AddStr(x); s.Add(suf); RETURN s.Done()
	END Suf;

	PROCEDURE GId (x: Str; IN suf: ARRAY OF CHAR; line, col: INTEGER): A.Ident;
	BEGIN
		RETURN A.NewIdent(Suf(x, suf), line, col)
	END GId;

	PROCEDURE BoolL (v: BOOLEAN; line, col: INTEGER): A.BoolLit;
		VAR b: A.BoolLit;
	BEGIN
		NEW(b); b.value := v; A.SetPos(b, line, col); RETURN b
	END BoolL;

	PROCEDURE GSet (x: Str; IN suf: ARRAY OF CHAR; v: A.Expr; out: A.List; line, col: INTEGER);
		VAR a: A.Assign;
	BEGIN
		NEW(a); a.target := GId(x, suf, line, col); a.value := v; A.SetPos(a, line, col); out.Add(a)
	END GSet;

	PROCEDURE GChk (cond: A.Expr; IN what: ARRAY OF CHAR; x: Str; IN rest: ARRAY OF CHAR; out: A.List; line, col: INTEGER);
	(* призрачная проверка с меткой "ownership: <what><x><rest>" *)
		VAR a: A.Assert; s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add("ownership: "); s.Add(what); IF x # NIL THEN s.AddStr(x) END; s.Add(rest);
		NEW(a); a.cond := cond; a.trap := NIL; a.ghost := TRUE; a.code := 0; a.tag := s.Done(); A.SetPos(a, line, col); out.Add(a)
	END GChk;

	PROCEDURE^ UsesE (pr: A.ProcDecl; e: A.Expr; seen: A.Names; out: A.List);

	PROCEDURE UsesL (pr: A.ProcDecl; l: A.List; seen: A.Names; out: A.List);
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO UsesE(pr, l.Get(i)(A.Expr), seen, out) END
	END UsesL;

	PROCEDURE UsesE (pr: A.ProcDecl; e: A.Expr; seen: A.Names; out: A.List);
	(* чтение отслеживаемой x — ASSERT(x__live) (один раз на оператор) *)
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.Ident DO
			IF Tracked(pr, e.name) & (seen.Index(e.name^) < 0) THEN
				seen.Add(e.name); GChk(GId(e.name, "__live", e.line, e.col), "", e.name, " used after it was moved or given away", out, e.line, e.col)
			END
		| e: A.Field DO UsesE(pr, e.base, seen, out)
		| e: A.Index DO UsesE(pr, e.base, seen, out); UsesE(pr, e.index, seen, out)
		| e: A.Deref DO UsesE(pr, e.base, seen, out)
		| e: A.TypeGuard DO UsesE(pr, e.base, seen, out)
		| e: A.CallExpr DO UsesE(pr, e.callee, seen, out); UsesL(pr, e.args, seen, out)
		| e: A.BinOp DO UsesE(pr, e.left, seen, out); UsesE(pr, e.right, seen, out)
		| e: A.UnOp DO UsesE(pr, e.operand, seen, out)
		ELSE
		END
	END UsesE;

	PROCEDURE^ GivesE (pr: A.ProcDecl; e: A.Expr; pre, post: A.List);

	PROCEDURE GivesArgs (pr: A.ProcDecl; callee: A.Expr; args: A.List; pre, post: A.List; line, col: INTEGER);
	(* аргументы вызова: в забираемый параметр — только владеющая живая ссылка; после вызова она мертва *)
		VAR i, off, k: INTEGER; pd: A.ProcDecl; a: A.Expr; nm: Str;
	BEGIN
		nm := Callee(pr, callee, pd, off);
		FOR i := 0 TO args.len - 1 DO
			a := args.Get(i)(A.Expr);
			IF TakesC(pd, nm, i + off) THEN
				k := ValKind(pr, a);
				IF k = 1 THEN
					GChk(GId(a(A.Ident).name, "__mov", a.line, a.col), "", a(A.Ident).name, " is borrowed and cannot be given away", pre, a.line, a.col);
					GSet(a(A.Ident).name, "__live", BoolL(FALSE, a.line, a.col), post, a.line, a.col)
				ELSIF k = 2 THEN
					GChk(BoolL(FALSE, a.line, a.col), "a borrowed reference (not owned) is given to ", nm, "", pre, a.line, a.col)
				END
			END;
			GivesE(pr, a, pre, post)
		END
	END GivesArgs;

	PROCEDURE GivesE (pr: A.ProcDecl; e: A.Expr; pre, post: A.List);
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.CallExpr DO GivesArgs(pr, e.callee, e.args, pre, post, e.line, e.col)
		| e: A.BinOp DO GivesE(pr, e.left, pre, post); GivesE(pr, e.right, pre, post)
		| e: A.UnOp DO GivesE(pr, e.operand, pre, post)
		| e: A.Field DO GivesE(pr, e.base, pre, post)
		| e: A.Index DO GivesE(pr, e.base, pre, post); GivesE(pr, e.index, pre, post)
		ELSE
		END
	END GivesE;

	(* извлечение из контейнера: призрачное происхождение заёма. x := r.f[i] (r — переменная указательного
		типа-владельца, запись k политики) запоминает x__o<k> := TRUE, x__p<k> := r, x__i<k> := i. Запись в тот же слот
		(r.f[i] := v, сравнение по значениям r и i) делает первый такой заём владеющим (x__mov := TRUE: объект вынут,
		слот очищен или перезаписан) и снимает происхождение у всех заёмов этого слота: слот отдаёт объект один раз.
		Вызов процедуры (может вынуть объект из слота сам), запись в поле владельца, не распознанная как слот, и цикл
		(в начале тела и после него) снимают все происхождения. *)

	PROCEDURE SlotOf (pr: A.ProcDecl; e: A.Expr; OUT recv, idx: A.Expr; OUT k: INTEGER): BOOLEAN;
	(* e — r.f, r^.f или r.f[i] (один индекс без вызовов), r — переменная указательного типа-владельца, f — поле записи k *)
		VAR b: A.Expr; t: Str; kind, i: INTEGER;
	BEGIN
		recv := NIL; idx := NIL; k := -1; b := e;
		IF b IS A.Index THEN idx := b(A.Index).index; b := b(A.Index).base END;
		IF ~(b IS A.Field) THEN RETURN FALSE END;
		recv := b(A.Field).base; IF recv IS A.Deref THEN recv := recv(A.Deref).base END;
		IF ~(recv IS A.Ident) THEN RETURN FALSE END;
		t := DeclType(pr, recv(A.Ident).name, kind); IF t = NIL THEN RETURN FALSE END;
		FOR i := 0 TO ownT.len - 1 DO
			IF (ownT.Get(i)^ = t^) & (ownF.Get(i)^ = b(A.Field).name^) & (ownPtr.Get(i)^ = "1") THEN k := i END
		END;
		RETURN (k >= 0) & ((idx = NIL) OR ~HasCall(pr, idx))
	END SlotOf;

	PROCEDURE OwnFieldStore (e: A.Expr): BOOLEAN;
	(* запись в e может менять поле владения: e^ целиком или цепочка через поле с именем поля владения *)
	BEGIN
		IF e IS A.Deref THEN RETURN TRUE END;
		WHILE (e IS A.Index) OR (e IS A.Field) OR (e IS A.TypeGuard) OR (e IS A.Deref) DO
			IF e IS A.Index THEN e := e(A.Index).base
			ELSIF e IS A.Field THEN IF ownF.Index(e(A.Field).name^) >= 0 THEN RETURN TRUE END; e := e(A.Field).base
			ELSIF e IS A.TypeGuard THEN e := e(A.TypeGuard).base
			ELSE e := e(A.Deref).base
			END
		END;
		RETURN FALSE
	END OwnFieldStore;

	PROCEDURE Mentions (e: A.Expr; n: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.Ident DO RETURN e.name^ = n^
		| e: A.Field DO RETURN Mentions(e.base, n)
		| e: A.Index DO RETURN Mentions(e.base, n) OR Mentions(e.index, n)
		| e: A.Deref DO RETURN Mentions(e.base, n)
		| e: A.TypeGuard DO RETURN Mentions(e.base, n)
		| e: A.BinOp DO RETURN Mentions(e.left, n) OR Mentions(e.right, n)
		| e: A.UnOp DO RETURN Mentions(e.operand, n)
		| e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO IF Mentions(e.args.Get(i)(A.Expr), n) THEN RETURN TRUE END END
		ELSE
		END;
		RETURN FALSE
	END Mentions;

	PROCEDURE SufK (x: Str; IN suf: ARRAY OF CHAR; k: INTEGER): Str;
		VAR s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.AddStr(x); s.Add(suf); s.Int(k); RETURN s.Done()
	END SufK;

	PROCEDURE IdxOr0 (idx: A.Expr; line, col: INTEGER): A.Expr;
		VAR il: A.IntLit;
	BEGIN
		IF idx # NIL THEN RETURN idx END;
		NEW(il); il.value := 0; A.SetPos(il, line, col); RETURN il
	END IdxOr0;

	PROCEDURE SetK (x: Str; IN suf: ARRAY OF CHAR; k: INTEGER; v: A.Expr; out: A.List; line, col: INTEGER);
		VAR a: A.Assign;
	BEGIN
		NEW(a); a.target := A.NewIdent(SufK(x, suf, k), line, col); a.value := v; A.SetPos(a, line, col); out.Add(a)
	END SetK;

	PROCEDURE HasOrig (x: Str; k: INTEGER): BOOLEAN;
	BEGIN
		RETURN (ownOrig # NIL) & (ownOrig.Index(SufK(x, "#", k)^) >= 0)
	END HasOrig;

	PROCEDURE ClearOrig (x: Str; out: A.List; line, col: INTEGER);
		VAR k: INTEGER;
	BEGIN
		FOR k := 0 TO ownT.len - 1 DO IF HasOrig(x, k) THEN SetK(x, "__o", k, BoolL(FALSE, line, col), out, line, col) END END
	END ClearOrig;

	PROCEDURE OrigScan (pr: A.ProcDecl; l: A.List);
	(* ownOrig: x := r.f[i] с отслеживаемой x и слотом записи k *)
		VAR i, j, k: INTEGER; s: ANYPTR; r, idx: A.Expr;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i);
			WITH s: A.Assign DO
				IF (s.target IS A.Ident) & Tracked(pr, s.target(A.Ident).name) & SlotOf(pr, s.value, r, idx, k) THEN
					ownOrig.Add(SufK(s.target(A.Ident).name, "#", k))
				END
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO OrigScan(pr, s.branches.Get(j)(A.IfBranch).body) END;
				OrigScan(pr, s.elseBody)
			| s: A.While DO OrigScan(pr, s.body)
			| s: A.Repeat DO OrigScan(pr, s.body)
			| s: A.For DO OrigScan(pr, s.body)
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO OrigScan(pr, s.branches.Get(j)(A.CaseBranch).body) END;
				OrigScan(pr, s.elseBody)
			ELSE
			END
		END
	END OrigScan;

	PROCEDURE ClearAll (out: A.List; line, col: INTEGER);
		VAR i: INTEGER;
	BEGIN
		IF ownTracked # NIL THEN FOR i := 0 TO ownTracked.len - 1 DO ClearOrig(ownTracked.Get(i), out, line, col) END END
	END ClearAll;

	PROCEDURE SlotEq (x: Str; k: INTEGER; recv, idx: A.Expr; line, col: INTEGER): A.Expr;
	(* x__o<k> & (x__p<k> = r) & (x__i<k> = i) *)
		VAR a, b: A.Expr;
	BEGIN
		a := A.NewBinOp(ObvStr.New("="), A.NewIdent(SufK(x, "__p", k), line, col), A.NewIdent(recv(A.Ident).name, line, col), line, col);
		b := A.NewBinOp(ObvStr.New("="), A.NewIdent(SufK(x, "__i", k), line, col), IdxOr0(idx, line, col), line, col);
		RETURN A.NewBinOp(ObvStr.New("&"), A.NewIdent(SufK(x, "__o", k), line, col), A.NewBinOp(ObvStr.New("&"), a, b, line, col), line, col)
	END SlotEq;

	PROCEDURE TakeSlot (k: INTEGER; recv, idx: A.Expr; out: A.List; line, col: INTEGER);
	(* запись в слот r.f[i] записи k: первый живой заём из этого слота становится владеющим; происхождения слота сняты *)
		VAR ifs: A.If; br: A.IfBranch; i: INTEGER; x: Str;
	BEGIN
		IF ownTracked = NIL THEN RETURN END;
		NEW(ifs); ifs.branches := A.NewList(); ifs.elseBody := A.NewList(); A.SetPos(ifs, line, col);
		FOR i := 0 TO ownTracked.len - 1 DO
			x := ownTracked.Get(i);
			IF HasOrig(x, k) THEN NEW(br); br.body := A.NewList();
			br.cond := A.NewBinOp(ObvStr.New("&"), GId(x, "__live", line, col), SlotEq(x, k, recv, idx, line, col), line, col);
			GSet(x, "__mov", BoolL(TRUE, line, col), br.body, line, col); ifs.branches.Add(br) END
		END;
		IF ifs.branches.len = 0 THEN RETURN END;
		out.Add(ifs);
		FOR i := 0 TO ownTracked.len - 1 DO
			x := ownTracked.Get(i);
			IF HasOrig(x, k) THEN SetK(x, "__o", k, A.NewBinOp(ObvStr.New("&"), A.NewIdent(SufK(x, "__o", k), line, col),
				A.NewUnOp(ObvStr.New("~"), SlotEq(x, k, recv, idx, line, col), line, col), line, col), out, line, col) END
		END
	END TakeSlot;

	PROCEDURE StoreOut (pr: A.ProcDecl; target, value: A.Expr; out: A.List);
	(* присваивание target := value для линейного значения *)
		VAR k, tk, j: INTEGER; lbl, t, x: Str; line, col: INTEGER; ifs: A.If; br: A.IfBranch; r, idx: A.Expr;
	BEGIN
		line := target.line; col := target.col; k := ValKind(pr, value); x := NIL;
		IF k = 1 THEN x := value(A.Ident).name END;
		IF (target IS A.Ident) & Tracked(pr, target(A.Ident).name) THEN
			t := target(A.Ident).name;
			IF k = 1 THEN
				IF x^ # t^ THEN	(* y := x: x владеющая — перемещение; заёмная — копия займа *)
					GSet(t, "__mov", GId(x, "__mov", line, col), out, line, col);
					NEW(ifs); ifs.branches := A.NewList(); ifs.elseBody := A.NewList(); A.SetPos(ifs, line, col);
					NEW(br); br.cond := GId(x, "__mov", line, col); br.body := A.NewList(); ifs.branches.Add(br);
					GSet(x, "__live", BoolL(FALSE, line, col), br.body, line, col); out.Add(ifs);
					GSet(t, "__live", BoolL(TRUE, line, col), out, line, col)
				END
			ELSE
				GSet(t, "__live", BoolL(TRUE, line, col), out, line, col);
				GSet(t, "__mov", BoolL(k # 2, line, col), out, line, col)
			END;
			IF (x = NIL) OR (x^ # t^) THEN ClearOrig(t, out, line, col) END;
			IF (k = 2) & SlotOf(pr, value, r, idx, j) & ~Mentions(r, t) & ~Mentions(idx, t) THEN
				SetK(t, "__o", j, BoolL(TRUE, line, col), out, line, col);
				SetK(t, "__p", j, A.NewIdent(r(A.Ident).name, line, col), out, line, col);
				SetK(t, "__i", j, IdxOr0(idx, line, col), out, line, col)
			END
		ELSIF OwnerField(pr, target, lbl) OR ((target IS A.Ident) & (DeclType(pr, target(A.Ident).name, tk) # NIL) & (tk = 3)) THEN
			IF lbl = NIL THEN lbl := target(A.Ident).name END;
			IF k = 1 THEN
				GChk(GId(x, "__mov", line, col), "", x, " is borrowed and cannot be moved into ", out, line, col);
				out.Get(out.len - 1)(A.Assert).tag := Suf(out.Get(out.len - 1)(A.Assert).tag, lbl^);
				GSet(x, "__live", BoolL(FALSE, line, col), out, line, col)
			ELSIF k = 2 THEN
				GChk(BoolL(FALSE, line, col), "a borrowed reference (not owned) is stored into ", lbl, ": two owning references (alias)", out, line, col)
			END
		ELSIF (k = 1) OR (k = 2) THEN
			GChk(BoolL(FALSE, line, col), "a linear reference is stored outside an owner (global variable or non-owner field)", NIL, "", out, line, col)
		END
	END StoreOut;

	PROCEDURE^ OwnList (pr: A.ProcDecl; l: A.List): A.List;

	PROCEDURE FlagSets (pr: A.ProcDecl; l: A.List; names: A.Names);
	(* призрачные флаги, которым в l присваивается не TRUE (для инварианта цикла) *)
		VAR i, j: INTEGER; s: ANYPTR;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i);
			WITH s: A.Assign DO
				IF (s.target IS A.Ident) & ~((s.value IS A.BoolLit) & s.value(A.BoolLit).value) & (names.Index(s.target(A.Ident).name^) < 0) THEN
					names.Add(s.target(A.Ident).name)
				END
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO FlagSets(pr, s.branches.Get(j)(A.IfBranch).body, names) END;
				FlagSets(pr, s.elseBody, names)
			| s: A.While DO FlagSets(pr, s.body, names)
			| s: A.Repeat DO FlagSets(pr, s.body, names)
			| s: A.For DO FlagSets(pr, s.body, names)
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO FlagSets(pr, s.branches.Get(j)(A.CaseBranch).body, names) END;
				FlagSets(pr, s.elseBody, names)
			ELSE
			END
		END
	END FlagSets;

	PROCEDURE LoopFlags (pr: A.ProcDecl; s: A.Stmt; body: A.List; VAR la: A.LoopAnnotation; out: A.List);
	(* флаг f, который тело цикла не сбрасывает: снимок f__0 := f перед циклом, инвариант f__0 -> f *)
		VAR i: INTEGER; v: A.VarDecl; bad: A.Names; f: Str; inv: A.Expr; line, col: INTEGER;

		PROCEDURE One (IN suf: ARRAY OF CHAR);
		BEGIN
			f := Suf(v.name, suf);
			IF bad.Index(f^) < 0 THEN
				GSet(f, "__0", A.NewIdent(f, line, col), out, line, col);
				IF la = NIL THEN NEW(la); la.invariants := A.NewList(); la.variant := NIL; la.pureNoVariant := FALSE END;
				inv := A.NewBinOp(ObvStr.New("OR"), A.NewUnOp(ObvStr.New("~"), GId(f, "__0", line, col), line, col), A.NewIdent(f, line, col), line, col);
				la.invariants.Add(inv)
			END
		END One;

	BEGIN
		line := s.line; col := s.col; bad := A.NewNames(); FlagSets(pr, body, bad);
		FOR i := 0 TO pr.vars.len - 1 DO
			v := pr.vars.Get(i)(A.VarDecl);
			IF (TName(v.type) # NIL) & (TName(v.type)^ = "BOOLEAN") & (ObvStr.Len(v.name^) > 6)
				& (ObvStr.Sub(v.name^, ObvStr.Len(v.name^) - 6, 6)^ = "__live") THEN
				v := FindVar(pr.vars, ObvStr.Sub(v.name^, 0, ObvStr.Len(v.name^) - 6));
				IF v # NIL THEN One("__live"); One("__mov") END
			END
		END;
		FOR i := 0 TO pr.params.len - 1 DO
			IF Tracked(pr, pr.params.Get(i)(A.Param).name) THEN
				NEW(v); v.name := pr.params.Get(i)(A.Param).name; One("__live"); One("__mov")
			END
		END
	END LoopFlags;

	PROCEDURE ClearFirst (l: A.List; line, col: INTEGER): A.List;
	(* l с ClearAll в начале *)
		VAR r: A.List;
	BEGIN
		r := A.NewList(); ClearAll(r, line, col); r.AddAll(l); RETURN r
	END ClearFirst;

	PROCEDURE SlotStore (pr: A.ProcDecl; target: A.Expr; out: A.List; line, col: INTEGER);
	(* запись в target: слот владельца — извлечение (TakeSlot); иное поле владения — все происхождения сняты *)
		VAR r, idx: A.Expr; k: INTEGER;
	BEGIN
		IF SlotOf(pr, target, r, idx, k) THEN TakeSlot(k, r, idx, out, line, col)
		ELSIF OwnFieldStore(target) THEN ClearAll(out, line, col)
		END
	END SlotStore;

	PROCEDURE OwnStmt (pr: A.ProcDecl; s: ANYPTR; out: A.List);
		VAR seen: A.Names; post: A.List; i, k: INTEGER; br: A.IfBranch; ce: A.CallExpr; line, col: INTEGER; snap: A.List;
			call: BOOLEAN;
	BEGIN
		seen := A.NewNames(); post := A.NewList(); line := s(A.Node).line; col := s(A.Node).col;
		WITH s: A.Assign DO
			call := HasCall(pr, s.value) OR HasCall(pr, s.target);
			IF call THEN ClearAll(out, line, col) END;
			UsesE(pr, s.value, seen, out);
			IF ~(s.target IS A.Ident) THEN UsesE(pr, s.target, seen, out) END;
			GivesE(pr, s.value, out, post);
			IF ~call & ~(s.target IS A.Ident) THEN SlotStore(pr, s.target, out, line, col) END;
			StoreOut(pr, s.target, s.value, post);
			out.Add(s); out.AddAll(post);
			IF call THEN ClearAll(out, line, col) END
		| s: A.CallStmt DO
			IF (s.callee IS A.Ident) & (s.callee(A.Ident).name^ = "NEW") & (s.args.len >= 1) & (s.args.Get(0) IS A.Ident)
				& Tracked(pr, s.args.Get(0)(A.Ident).name) THEN
				out.Add(s);
				GSet(s.args.Get(0)(A.Ident).name, "__live", BoolL(TRUE, line, col), out, line, col);
				GSet(s.args.Get(0)(A.Ident).name, "__mov", BoolL(TRUE, line, col), out, line, col);
				ClearOrig(s.args.Get(0)(A.Ident).name, out, line, col)
			ELSE
				NEW(ce); ce.callee := s.callee; ce.args := s.args; A.SetPos(ce, line, col);
				call := HasCall(pr, ce) OR (s.callee IS A.Field);
				IF call THEN ClearAll(out, line, col) END;
				IF (s.callee IS A.Ident) & (s.callee(A.Ident).name^ = "NEW") & (s.args.len >= 1) & ~(s.args.Get(0) IS A.Ident) THEN
					SlotStore(pr, s.args.Get(0)(A.Expr), out, line, col)
				END;
				UsesE(pr, ce, seen, out); GivesE(pr, ce, out, post); out.Add(s); out.AddAll(post);
				IF call THEN ClearAll(out, line, col) END
			END
		| s: A.Return DO
			UsesE(pr, s.value, seen, out); GivesE(pr, s.value, out, post);
			IF s.value # NIL THEN
				k := ValKind(pr, s.value);
				IF k = 1 THEN
					GChk(GId(s.value(A.Ident).name, "__mov", line, col), "", s.value(A.Ident).name, " is borrowed and cannot be returned", out, line, col)
				ELSIF k = 2 THEN
					GChk(BoolL(FALSE, line, col), "a borrowed reference (not owned) is returned", NIL, "", out, line, col)
				END
			END;
			out.Add(s)
		| s: A.If DO
			call := FALSE;
			FOR i := 0 TO s.branches.len - 1 DO IF HasCall(pr, s.branches.Get(i)(A.IfBranch).cond) THEN call := TRUE END END;
			IF call THEN ClearAll(out, line, col) END;
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch); UsesE(pr, br.cond, seen, out); GivesE(pr, br.cond, out, post);
				br.body := OwnList(pr, br.body);
				IF call THEN br.body := ClearFirst(br.body, line, col) END
			END;
			s.elseBody := OwnList(pr, s.elseBody);
			IF call THEN s.elseBody := ClearFirst(s.elseBody, line, col) END;
			out.AddAll(post); out.Add(s)
		| s: A.While DO
			UsesE(pr, s.cond, seen, out); snap := A.NewList();
			s.body := ClearFirst(OwnList(pr, s.body), line, col);
			UsesE(pr, s.cond, A.NewNames(), s.body);
			GivesE(pr, s.cond, snap, post);
			IF post.len > 0 THEN Fail("Formal: giving a linear reference in a loop condition is not supported", line, col); RETURN END;
			LoopFlags(pr, s, s.body, s.loopAnnotation, out); out.AddAll(snap); out.Add(s); ClearAll(out, line, col)
		| s: A.Repeat DO
			s.body := ClearFirst(OwnList(pr, s.body), line, col);
			UsesE(pr, s.cond, seen, s.body); GivesE(pr, s.cond, s.body, post);
			IF post.len > 0 THEN Fail("Formal: giving a linear reference in a loop condition is not supported", line, col); RETURN END;
			LoopFlags(pr, s, s.body, s.loopAnnotation, out); out.Add(s); ClearAll(out, line, col)
		| s: A.For DO
			UsesE(pr, s.start, seen, out); UsesE(pr, s.end, seen, out);
			s.body := ClearFirst(OwnList(pr, s.body), line, col);
			LoopFlags(pr, s, s.body, s.loopAnnotation, out); out.Add(s); ClearAll(out, line, col)
		| s: A.Case DO
			IF HasCall(pr, s.expr) THEN ClearAll(out, line, col) END;
			UsesE(pr, s.expr, seen, out);
			FOR i := 0 TO s.branches.len - 1 DO
				s.branches.Get(i)(A.CaseBranch).body := OwnList(pr, s.branches.Get(i)(A.CaseBranch).body)
			END;
			s.elseBody := OwnList(pr, s.elseBody); out.Add(s)
		| s: A.Assert DO
			IF ~s.ghost THEN IF HasCall(pr, s.cond) THEN ClearAll(out, line, col) END; UsesE(pr, s.cond, seen, out) END; out.Add(s)
		ELSE out.Add(s)
		END
	END OwnStmt;

	PROCEDURE OwnList (pr: A.ProcDecl; l: A.List): A.List;
		VAR out: A.List; i: INTEGER;
	BEGIN
		out := A.NewList();
		FOR i := 0 TO l.len - 1 DO IF err = NIL THEN OwnStmt(pr, l.Get(i), out) END END;
		RETURN out
	END OwnList;

	PROCEDURE OwnProc (pr: A.ProcDecl);
		VAR i, k: INTEGER; n: Str; tracked: A.Names; init, body: A.List; v: A.VarDecl; nt: A.NamedType; line, col: INTEGER;
	BEGIN
		tracked := A.NewNames();
		FOR i := 0 TO pr.params.len - 1 DO n := pr.params.Get(i)(A.Param).name; IF Tracked(pr, n) THEN tracked.Add(n) END END;
		FOR i := 0 TO pr.vars.len - 1 DO n := pr.vars.Get(i)(A.VarDecl).name; IF Tracked(pr, n) THEN tracked.Add(n) END END;
		line := pr.line; col := pr.col;
		FOR i := 0 TO tracked.len - 1 DO
			FOR k := 0 TO 3 DO
				NEW(v); A.SetPos(v, line, col); v.exported := FALSE; v.writable := FALSE;
				CASE k OF 0: v.name := Suf(tracked.Get(i), "__live") | 1: v.name := Suf(tracked.Get(i), "__mov")
				| 2: v.name := Suf(tracked.Get(i), "__live__0") | 3: v.name := Suf(tracked.Get(i), "__mov__0")
				END;
				NEW(nt); nt.name := ObvStr.New("BOOLEAN"); A.SetPos(nt, line, col); v.type := nt; pr.vars.Add(v)
			END
		END;
		ownOrig := A.NewNames(); OrigScan(pr, pr.body);
		FOR i := 0 TO tracked.len - 1 DO
			FOR k := 0 TO ownT.len - 1 DO
				IF HasOrig(tracked.Get(i), k) THEN
					NEW(v); A.SetPos(v, line, col); v.exported := FALSE; v.writable := FALSE; v.name := SufK(tracked.Get(i), "__o", k);
					NEW(nt); nt.name := ObvStr.New("BOOLEAN"); A.SetPos(nt, line, col); v.type := nt; pr.vars.Add(v);
					NEW(v); A.SetPos(v, line, col); v.exported := FALSE; v.writable := FALSE; v.name := SufK(tracked.Get(i), "__p", k);
					NEW(nt); nt.name := ownT.Get(k); A.SetPos(nt, line, col); v.type := nt; pr.vars.Add(v);
					NEW(v); A.SetPos(v, line, col); v.exported := FALSE; v.writable := FALSE; v.name := SufK(tracked.Get(i), "__i", k);
					NEW(nt); nt.name := ObvStr.New("INTEGER"); A.SetPos(nt, line, col); v.type := nt; pr.vars.Add(v)
				END
			END
		END;
		ownTracked := tracked;
		body := OwnList(pr, pr.body);
		(* вход: все отслеживаемые живы и владеющие (параметр-значение: забираемый — передан, иначе заём вызывающего,
			который вызываемая не может сохранить); после ведущих ASSERT (предусловия CP) *)
		init := A.NewList(); i := 0;
		WHILE (i < body.len) & (body.Get(i) IS A.Assert) & ~body.Get(i)(A.Assert).ghost DO init.Add(body.Get(i)); INC(i) END;
		FOR k := 0 TO tracked.len - 1 DO
			GSet(tracked.Get(k), "__live", BoolL(TRUE, line, col), init, line, col);
			GSet(tracked.Get(k), "__mov", BoolL(TRUE, line, col), init, line, col);
			ClearOrig(tracked.Get(k), init, line, col)
		END;
		WHILE i < body.len DO init.Add(body.Get(i)); INC(i) END;
		pr.body := init
	END OwnProc;

	PROCEDURE Policy (m: A.Module);
	(* первый блок IF Formal.check в BEGIN модуля — политика владения; блок удаляется из тела *)
		VAR body, rest: A.List; j, i: INTEGER; x: ANYPTR; callee: A.Expr; args: A.List; td: A.TypeDecl; t: A.TypeExpr; ok: BOOLEAN;
			r: Carried; an: A.Annotation; s: ObvStr.Builder;

		PROCEDURE Type (n: Str): A.TypeDecl;
			VAR k: INTEGER;
		BEGIN
			FOR k := 0 TO m.types.len - 1 DO IF m.types.Get(k)(A.TypeDecl).name^ = n^ THEN RETURN m.types.Get(k)(A.TypeDecl) END END;
			RETURN NIL
		END Type;

		PROCEDURE StrArg (k: INTEGER): Str;
		BEGIN
			IF Arg(args, k) IS A.StrLit THEN RETURN Arg(args, k)(A.StrLit).value
			ELSIF Arg(args, k) IS A.CharLit THEN s := ObvStr.NewBuilder(); s.Char(CHR(Arg(args, k)(A.CharLit).value)); RETURN s.Done()
			END;
			RETURN NIL
		END StrArg;

	BEGIN
		IF (m.body.len = 0) OR ~IsBlock(m.body.Get(0)) THEN RETURN END;
		body := BlockBody(m.body.Get(0));
		FOR j := 0 TO body.len - 1 DO
			x := body.Get(j);
			IF ~CallOf(x, callee, args) OR ~(IsF(callee, "Linear") & (args.len = 1) OR IsF(callee, "Owner") & (args.len = 2))
				OR (StrArg(0) = NIL) OR (args.len = 2) & (StrArg(1) = NIL) THEN
				Fail('Formal: the module policy block admits only Formal.Linear("T") and Formal.Owner("R", "field")', x(A.Node).line, x(A.Node).col);
				RETURN
			END;
			td := Type(StrArg(0));
			IF td = NIL THEN FailN("Formal: module policy: no type ", StrArg(0), " in this module", x(A.Node).line, x(A.Node).col); RETURN END;
			IF IsF(callee, "Linear") THEN
				IF ~(td.type IS A.PointerType) THEN
					FailN("Formal.Linear: ", StrArg(0), " is not a pointer type", x(A.Node).line, x(A.Node).col); RETURN
				END;
				linTypes.Add(StrArg(0)); r := Carry(ObvStr.New(""), "linear", x(A.Node).line);
				s := ObvStr.NewBuilder(); s.Add("linear "); s.AddStr(StrArg(0))
			ELSE
				t := td.type; IF t IS A.PointerType THEN t := t(A.PointerType).target END;
				WHILE (t # NIL) & (t IS A.NamedType) & (Type(t(A.NamedType).name) # NIL) DO t := Type(t(A.NamedType).name).type END;
				ok := FALSE;
				IF (t # NIL) & (t IS A.RecordType) THEN
					FOR i := 0 TO t(A.RecordType).fields.len - 1 DO
						IF t(A.RecordType).fields.Get(i)(A.FieldDecl).name^ = StrArg(1)^ THEN ok := TRUE END
					END
				END;
				IF ~ok THEN FailN("Formal.Owner: no field ", StrArg(1), " in the record of the owner type", x(A.Node).line, x(A.Node).col); RETURN END;
				ownT.Add(StrArg(0)); ownF.Add(StrArg(1)); r := Carry(ObvStr.New(""), "owner", x(A.Node).line);
				IF td.type IS A.PointerType THEN ownPtr.Add(ObvStr.New("1")) ELSE ownPtr.Add(ObvStr.New("0")) END;
				s := ObvStr.NewBuilder(); s.Add("owner "); s.AddStr(StrArg(0)); s.Char("."); s.AddStr(StrArg(1))
			END;
			an := A.NewAnnotation(s.Done(), x(A.Node).line, x(A.Node).col); r.ann.Add(an)
		END;
		rest := A.NewList(); FOR j := 1 TO m.body.len - 1 DO rest.Add(m.body.Get(j)) END;
		m.body := rest
	END Policy;

	PROCEDURE ScanPolicy (a, text: Str);
	(* (*@ ownership: linear T | takes P.x #i | gives F | owner R.f *) в тексте .def модуля с псевдонимом a *)
		VAR i, j, n, e, k, v: INTEGER; c, w, arg: Str;

		PROCEDURE At (p: INTEGER; IN pat: ARRAY OF CHAR): BOOLEAN;
			VAR q: INTEGER;
		BEGIN
			q := 0; WHILE (pat[q] # 0X) & (p + q < n) & (text[p + q] = pat[q]) DO INC(q) END;
			RETURN pat[q] = 0X
		END At;

	BEGIN
		n := ObvStr.Len(text^); i := 0;
		WHILE i < n DO
			IF At(i, "(*@") THEN
				j := i + 3; WHILE (j < n) & ~At(j, "*)") DO INC(j) END;
				k := i + 3; WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
				IF At(k, "ownership:") THEN
					INC(k, 10); WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
					e := k; WHILE (e < j) & ~ObvStr.IsSpace(text[e]) DO INC(e) END;
					w := ObvStr.Sub(text^, k, e - k);
					k := e; WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
					e := k; WHILE (e < j) & ~ObvStr.IsSpace(text[e]) DO INC(e) END;
					arg := ObvStr.Sub(text^, k, e - k);
					IF (w^ = "linear") & (arg^ # "") THEN linTypes.Add(Dot(a, arg))
					ELSIF (w^ = "gives") & (arg^ # "") THEN impGives.Add(Dot(a, arg))
					ELSIF w^ = "takes" THEN
						(* arg = P.x; затем #i *)
						v := 0; WHILE (arg[v] # 0X) & (arg[v] # ".") DO INC(v) END;
						c := ObvStr.Sub(arg^, 0, v);
						k := e; WHILE (k < j) & (text[k] # "#") DO INC(k) END;
						IF k < j THEN
							INC(k); v := 0; WHILE (k < j) & (text[k] >= "0") & (text[k] <= "9") DO v := v * 10 + ORD(text[k]) - ORD("0"); INC(k) END;
							w := Dot(a, c); arg := SufK(w, "#", v); impTakes.Add(arg)
						END
					END
				END;
				i := j + 2
			ELSE INC(i)
			END
		END
	END ScanPolicy;

	PROCEDURE ImportPolicies (m: A.Module);
	(* политика владения импортных модулей: аннотации (*@ ownership: ... *) их заглушек M.def в каталогах --stubs *)
		VAR i, d, n: INTEGER; r, dir: Str; raw: ObvBuf.Buffer; found: BOOLEAN; b: ObvStr.Builder;
	BEGIN
		IF (stubDirs = NIL) OR (m.importAliases = NIL) OR (m.importReals = NIL) OR m.isDefinition THEN RETURN END;
		FOR i := 0 TO m.importAliases.len - 1 DO
			r := m.importReals.Get(i);
			IF r^ # "Formal" THEN
				found := FALSE; d := 0;
				WHILE ~found & (d < stubDirs.len) DO
					dir := stubDirs.Get(d); n := ObvStr.Len(dir^);
					b := ObvStr.NewBuilder(); b.AddStr(dir); IF (n > 0) & (dir[n - 1] # "/") THEN b.Char("/") END; b.AddStr(r); b.Add(".def");
					raw := ObvBuf.New();
					IF ObvJsonIo.ReadFile(b.Done()^, raw) THEN found := TRUE; ScanPolicy(m.importAliases.Get(i), ObvStr.Decode(raw, TRUE)) END;
					INC(d)
				END
			END
		END
	END ImportPolicies;

	PROCEDURE Own (m: A.Module);
		VAR i, k, j: INTEGER; pd: A.ProcDecl; r: Carried; n: Str; s: ObvStr.Builder;
	BEGIN
		ownMod := m;
		InferTakes(m);
		(* для ObvStubGen: "P.x #i" (i — номер параметра, приёмник — 0) и функции с линейным результатом *)
		FOR i := 0 TO takes.len - 1 DO
			n := takes.Get(i); s := ObvStr.NewBuilder(); s.AddStr(n);
			j := 0; WHILE (n[j] # 0X) & (n[j] # ".") DO INC(j) END;
			FOR k := 0 TO m.procs.len - 1 DO
				pd := m.procs.Get(k)(A.ProcDecl);
				IF (n[j] = ".") & (pd.name^ = ObvStr.Sub(n^, 0, j)^) & (ParIdx(pd, ObvStr.Sub(n^, j + 1, ObvStr.Len(n^) - j - 1)) >= 0) THEN
					s.Add(" #"); s.Int(ParIdx(pd, ObvStr.Sub(n^, j + 1, ObvStr.Len(n^) - j - 1)))
				END
			END;
			r := Carry(ObvStr.New(""), "takes", 0); r.params.Add(s.Done())
		END;
		FOR k := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(k)(A.ProcDecl); n := TName(pd.returnType);
			IF IsLin(n) & ~HasDot(n) THEN r := Carry(ObvStr.New(""), "gives", 0); r.params.Add(pd.name) END
		END;
		IF linTypes.len = 0 THEN RETURN END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF ~pd.dynSpec & ~pd.headingOnly & (err = NIL) THEN OwnProc(pd) END
		END
	END Own;

	PROCEDURE SameParams (a, b: A.List): BOOLEAN;
	(* имена, способ передачи и (для именованных) типы совпадают *)
		VAR i: INTEGER; x, y: A.Param;
	BEGIN
		IF a.len # b.len THEN RETURN FALSE END;
		FOR i := 0 TO a.len - 1 DO
			x := a.Get(i)(A.Param); y := b.Get(i)(A.Param);
			IF (x.name^ # y.name^) OR (x.byVar # y.byVar) OR (x.inMode # y.inMode) THEN RETURN FALSE END;
			IF (x.type IS A.NamedType) & (y.type IS A.NamedType) & (x.type(A.NamedType).name^ # y.type(A.NamedType).name^) THEN RETURN FALSE END
		END;
		RETURN TRUE
	END SameParams;

	PROCEDURE SameType (a, b: A.TypeExpr): BOOLEAN;
	BEGIN
		IF (a = NIL) OR (b = NIL) THEN RETURN (a = NIL) & (b = NIL) END;
		RETURN ~(a IS A.NamedType) OR ~(b IS A.NamedType) OR (a(A.NamedType).name^ = b(A.NamedType).name^)
	END SameType;

	PROCEDURE Specs (m: A.Module);
	(* процедуры-контракты X_Contract: X — процедурный тип модуля: requires/ensures — аннотации типа (как (*@ *) перед
		типом), процедура удаляется; иначе — спецификация метода X = T_M (ObvCpLower.LinkContracts): тела нет *)
		VAR i, k: INTEGER; pd: A.ProcDecl; td: A.TypeDecl; target: Str; pt: A.ProcType;
	BEGIN
		FOR i := 0 TO specs.len - 1 DO
			pd := NIL;
			FOR k := 0 TO m.procs.len - 1 DO IF m.procs.Get(k)(A.ProcDecl).name^ = specs.Get(i)^ THEN pd := m.procs.Get(k)(A.ProcDecl) END END;
			IF pd = NIL THEN RETURN END;	(* уровень модуля проверен в Proc *)
			target := ObvStr.Sub(pd.name^, 0, ObvStr.Len(pd.name^) - 9);
			td := NIL;
			FOR k := 0 TO m.types.len - 1 DO IF m.types.Get(k)(A.TypeDecl).name^ = target^ THEN td := m.types.Get(k)(A.TypeDecl) END END;
			IF td # NIL THEN
				IF ~(td.type IS A.ProcType) THEN FailN("Formal.Contract: type ", target, " is not a procedure type", pd.line, pd.col); RETURN END;
				pt := td.type(A.ProcType);
				IF ~SameParams(pt.params, pd.params) OR ~SameType(pt.returnType, pd.returnType) THEN
					FailN("Formal.Contract: the signature of the contract procedure differs from procedure type ", target,
						" (parameter names, modes and types must be the same)", pd.line, pd.col);
					RETURN
				END;
				td.annotations.AddAll(pd.annotations); removed.Add(pd.name); typeSpecs.Add(pd.name)
			ELSE
				pd.dynSpec := TRUE; pd.body := A.NewList(); pd.vars := A.NewList()
			END
		END
	END Specs;

	PROCEDURE Finish* (m: A.Module);
	(** конец модуля: процедуры-спецификации и леммы — аннотации первой оставшейся процедуры; импорт Formal снят *)
		VAR keep: A.List; i, k: INTEGER; pd: A.ProcDecl; imps: A.Names;
	BEGIN
		IF (alias = NIL) & (m.importAliases # NIL) & (m.importReals # NIL) THEN SetImports(m.importAliases, m.importReals) END;
		IF err # NIL THEN RETURN END;
		IF alias = NIL THEN	(* клиент без Formal: политика владения импортных модулей (13.10) *)
			ImportPolicies(m); IF linTypes.len > 0 THEN Own(m) END;
			RETURN
		END;
		Policy(m); IF err # NIL THEN RETURN END;
		ImportPolicies(m);
		Specs(m); IF err # NIL THEN RETURN END;
		FOR i := 0 TO removed.len - 1 DO
			pd := NIL;
			FOR k := 0 TO m.procs.len - 1 DO IF m.procs.Get(k)(A.ProcDecl).name^ = removed.Get(i)^ THEN pd := m.procs.Get(k)(A.ProcDecl) END END;
			IF pd = NIL THEN FailN("Formal: specification function or lemma ", removed.Get(i), " must be declared at module level", m.line, m.col); RETURN END
		END;
		keep := A.NewList();
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl); IF removed.Index(pd.name^) < 0 THEN keep.Add(pd) END
		END;
		m.procs := keep;
		IF (linTypes.len > 0) OR (gives.len > 0) THEN Own(m); IF err # NIL THEN RETURN END END;
		IF blocks.len > 0 THEN
			IF keep.len = 0 THEN Fail("Formal: a module with specification functions or lemmas needs at least one ordinary procedure", m.line, m.col); RETURN END;
			k := 0; WHILE (k < keep.len - 1) & keep.Get(k)(A.ProcDecl).dynSpec DO INC(k) END;
			pd := keep.Get(k)(A.ProcDecl);
			FOR i := 0 TO blocks.len - 1 DO pd.annotations.Add(blocks.Get(i)) END
		END;
		imps := A.NewNames();
		FOR i := 0 TO m.imports.len - 1 DO IF m.imports.Get(i)^ # alias^ THEN imps.Add(m.imports.Get(i)) END END;
		m.imports := imps
	END Finish;

BEGIN
	Reset
END ObvFormal.
