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
			inv: BOOLEAN;	(* текущее предложение — инвариант цикла (old разрешён: значение на входе процедуры) *)
			spec: BOOLEAN	(* процедура-контракт (Formal.Contract) *)
		END;
		Carried* = POINTER TO RECORD	(** для ObvStubGen: контракт или функция спецификаций, полученные из блоков *)
			proc*: Str;	(** процедура (контракт) или функция спецификаций *)
			kw*: Str;	(** "requires" | "ensures" | "modifies" | "pure" *)
			ann*: A.List;	(** of A.Annotation: текст (для "pure" — function/definition/measure) *)
			exprs*: A.List;	(** of A.Expr: выражения для разбора имён (для "pure" — определение и мера) *)
			params*: A.Names;	(** "pure" и предложения процедуры-контракта (Formal.Contract): параметры *)
			modes*: A.Names;	(** процедура-контракт: "VAR" | "IN" | "" по параметрам *)
			line*: INTEGER;
			layer*: BOOLEAN	(** из слоя аннотаций (.ann), а не из блоков Formal *)
		END;
		Machine = POINTER TO RECORD	(* машина состояний (TASK.md 16.1/16.2): Formal.States/Formal.Transition *)
			name: Str;
			states: A.Names;	(* имена состояний — целые константы модуля *)
			from, to, label: A.Names;	(* рёбра (параллельные списки); label "" — без вида сообщения *)
			line, col: INTEGER;
			vals: ARRAY 256 OF LONGINT;	(* значения состояний (параллельно states) *)
			imported: BOOLEAN;	(* из заглушки (*@ machine: ... *): имя "M.Chan", состояния — литералы vals *)
			literal: BOOLEAN;	(* Formal.Protocol: состояния s0..sn — литералы vals (констант модуля нет) *)
			payK, payT: A.Names;	(* Formal.Protocol "Req(Buf)": вид письма несёт объект линейного типа (передача владения) *)
			init: A.Names;	(* начальные состояния ("-> s" в Formal.Transition): запись поля состояния без F.To может их ставить *)
			fields: A.Names;	(* Formal.StateField(M, "T.f"): поля состояния, записи которых проверяются по рёбрам (16.1) *)
			sides, sends, recvs: A.Names	(* стороны диалога (тип корня выражения состояния) и виды сообщений
				" M1 M2 " — Formal.Send / Formal.Recv (16.2, двойственность) *)
		END;
		LiveGoal* = POINTER TO RECORD	(** цель живости (16.5): Formal.Eventually(goal) или Formal.LeadsTo(pre, goal) *)
			pre*, goal*: A.Expr;	(** pre = NIL — Eventually *)
			meas*: A.List;	(** Formal.Progress — компоненты лексикографической меры (A.Expr) по порядку *)
			fair*: A.Names;	(** Formal.Fair — справедливые шаги: WF множества как целого (WF_vars(A \/ B)) *)
			wit*: A.List;	(** параллельно fair: A.List свидетелей параметров шага (Formal.FairAt) *)
			line, col: INTEGER
		END;

		Pending = POINTER TO RECORD	(* Formal.In/To/Msg/Send/Recv: разбираются в Finish, когда политика модуля прочитана *)
			c: Ctx; kw: Str; e: A.Expr; set: Str; line, col: INTEGER
		END;

	VAR
		alias: Str;	(* "Formal" или псевдоним; NIL — модуль Formal не импортирован *)
		err*: Str; errLine*, errCol*: INTEGER;	(** первая ошибка (сбрасывается Reset) *)
		removed: A.Names;	(* процедуры-спецификации и леммы: из модуля удаляются *)
		blocks: A.List;	(* аннотации function/definition/measure/lemma/lean *)
		lemmas: A.List;	(* of Lemma *)
		tinvT, tinvP: A.Names;	(* Formal.TypeInv: тип записи -> процедура инварианта (аннотация типа invariant: P, в Finish) *)
		objInvs: A.List;	(* аннотации object invariant T: P из процедур Formal.ObjectInv (в модуль — в Finish) *)
		aliasN, aliasB, aliasF: A.Names;	(* Formal.Reach("f")/Formal.ListLen("f"): процедура -> встроенная функция, поле *)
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
		shared*: A.Names;	(** Formal.Shared(x): "P.x" — разделяемый заём (только чтение, &T) *)
		impShared: A.Names;	(* из .def: "L.P#i" — параметр i — разделяемый заём *)
		ownAware: A.Names;	(* псевдонимы импортных модулей, в .def которых есть аннотации ownership: (иначе линейный аргумент — передача) *)
		ownRo: BOOLEAN;	(* у текущей процедуры есть разделяемые параметры: у отслеживаемых есть x__ro *)
		ownTracked: A.Names;	(* отслеживаемые текущей процедуры (OwnProc) *)
		ownOrig: A.Names;	(* "x#k": в процедуре есть x := слот записи k (у x есть призрачное происхождение) *)
		rngT*: A.Names;	(** диапазоны (13.11): типы политики модуля Formal.Range и импортных (из .def: "L.T") *)
		rngLo, rngHi: ARRAY 64 OF LONGINT;	(* границы, параллельно rngT *)
		rngMod: A.Module;	(* модуль текущего анализа диапазонов *)
		rngScopes: A.List;	(* of A.ProcDecl: текущая процедура и объемлющие (изнутри наружу) *)
		rngIn: BOOLEAN;	(* в теле есть Formal.InRange *)
		rngDef: A.Names;
		rngS, rngSNZ: A.Names;	(* импортные структурные типы с диапазонной компонентой (из .def: (*@ range-struct: R [nozero] *)): "L.R";
			rngSNZ — параллельно: "1" — есть компонента диапазона без 0 *)
		rngFK, rngFT: A.Names;	(* поля и элементы импортных типов с диапазоном (из .def: (*@ range-field: T.f D *), (*@ range-field: T[] D *)):
			rngFK — "L.T.f" / "L.T[]", rngFT — параллельно диапазонный тип "L.D" *)	(* локальные, которым уже есть присваивание раньше по тексту (инвариант цикла) *)
		defMod: Str;	(* Formal.DefaultModifies политики модуля (рамка по умолчанию экспортных процедур); NIL — нет *)
		defModLine, defModCol: INTEGER;
		machines: A.List;	(* of Machine *)
		pending: A.List;	(* of Pending *)
		sysVars*: A.Names;	(** Formal.SystemState: переменные модуля — состояние системы (16.3) *)
		steps*: A.Names;	(** процедуры с Formal.Step *)
		sysInv*: A.Expr;	(** Formal.SystemInv (для bin/obv extract-tla; несколько — конъюнкция); NIL — нет *)
		tlaArrays*: BOOLEAN;	(** bin/obv extract-tla: шаги с параметрами и записи элементов массивов a[i] := v
			(значение — вызов "$EXCEPT"(a, i, v), начальный массив — "$ARR"(длина)) *)
		refines, refInit: A.Expr; refLine, refCol, initLine, initCol: INTEGER;	(* Formal.Refines / Formal.RefinesInit (16.4) *)
		specExpr*: PROCEDURE (text: Str; line: INTEGER): A.Expr;	(** ObvO7Parse: разбор выражения спецификации (NIL — ошибка) *)
		refMod: Str; refModLine, refModCol: INTEGER; absN: A.Names; absE: A.List;	(* Formal.RefinesModule("A") / Formal.AbsVar("v", e) (16.4) *)
		refProcs: A.Names;	(* Formal.RefinesModule("A", "P1 P2"): уточнение только у этих процедур (без проверки init); NIL — у всех экспортных *)
		absHid: A.Names;	(* Formal.AbsHidden("v w"): переменные A без образа в коде (история спецификации) *)
		rsProc, rsStep: A.Names; rsArgs: A.List;	(* Formal.RefinesStep("P", e1, ...) процедуры: свидетели параметров шага P *)
		riProc: A.Names; riE: A.List;	(* Formal.RefinesIf(cond): допущение окружения на входе *)
		rpProc: A.Names; rpE: A.List;	(* Formal.RefinesPremise(cond): следует из SystemInv A и RefinesIf (обязательство) *)
		tellP, tellM: A.Names;	(* Formal.Tells("Tell", "M"): процедура отправки письма акторам машины M (16.4) *)
		lives*: A.List;	(** LiveGoal: Formal.Eventually/LeadsTo с их Progress/Fair/FairAt (16.5) *)
		stubDirs*: A.Names;	(** каталоги --stubs (ObvCli): политика владения импортных модулей из M.def; не сбрасывается Reset *)
		impAliases, impReals: A.Names;	(* импорт модуля (SetImports): экземпляры лемм импортных модулей L.P(args) *)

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
		removed := A.NewNames(); blocks := A.NewList(); lemmas := A.NewList(); objInvs := A.NewList(); tinvT := A.NewNames(); tinvP := A.NewNames();
		aliasN := A.NewNames(); aliasB := A.NewNames(); aliasF := A.NewNames(); fresh := 0; carried := A.NewList();
		specs := A.NewNames(); typeSpecs := A.NewNames();
		linTypes := A.NewNames(); ownT := A.NewNames(); ownF := A.NewNames(); gives := A.NewNames(); takes := A.NewNames();
		ownPtr := A.NewNames(); impTakes := A.NewNames(); impGives := A.NewNames(); rngT := A.NewNames(); rngIn := FALSE;
		shared := A.NewNames(); impShared := A.NewNames(); ownAware := A.NewNames(); ownRo := FALSE;
		rngS := A.NewNames(); rngSNZ := A.NewNames(); rngFK := A.NewNames(); rngFT := A.NewNames();
		defMod := NIL;
		machines := A.NewList(); pending := A.NewList(); sysVars := A.NewNames(); steps := A.NewNames();
		refines := NIL; refInit := NIL; refMod := NIL; absN := A.NewNames(); absE := A.NewList(); sysInv := NIL;
		refProcs := NIL; absHid := A.NewNames(); rsProc := A.NewNames(); rsStep := A.NewNames(); rsArgs := A.NewList();
		riProc := A.NewNames(); riE := A.NewList(); rpProc := A.NewNames(); rpE := A.NewList();
		tellP := A.NewNames(); tellM := A.NewNames(); lives := A.NewList()
	END Reset;

	PROCEDURE SetImports* (aliases, reals: A.Names);
	(** IMPORT [F :=] Formal: псевдоним *)
		VAR i: INTEGER;
	BEGIN
		alias := NIL; impAliases := aliases; impReals := reals;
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

	PROCEDURE ITE (cond, a, b: A.Expr): A.Expr;
		VAR args: A.List;
	BEGIN
		args := A.NewList(); args.Add(cond); args.Add(a); args.Add(b);
		RETURN NewCall("ITE", args, cond.line, cond.col)
	END ITE;

	PROCEDURE HasDot (n: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (n[i] # 0X) & (n[i] # ".") DO INC(i) END; RETURN n[i] = "."
	END HasDot;

	PROCEDURE Quant (c: Ctx; e: A.CallExpr): A.Expr;
	(* Formal.AllInt(x, P) / Formal.ExistsInt(x, P): FORALL x / EXISTS x; x — локальная INTEGER (связанная переменная);
		P = Formal.Implies(D, B) — область D и тело B (как FORALL x: D -> B); вложенный квантор того же вида сразу
		вторым аргументом — общий список переменных (AllInt(i, AllInt(j, ...)) = FORALL i, j: ...) *)
		VAR q, inner: A.QuantExpr; t: A.BoolLit; b, x: A.Expr; i: INTEGER;
	BEGIN
		x := Arg(e.args, 0);
		IF ~(x IS A.Ident) OR HasDot(x(A.Ident).name) THEN
			Fail("Formal.AllInt/Formal.ExistsInt: the first argument is the bound variable (a local INTEGER variable)", e.line, e.col); RETURN e
		END;
		NEW(q); A.SetPos(q, e.line, e.col); q.vars := A.NewNames(); q.vars.Add(x(A.Ident).name);
		IF IsF(e.callee, "AllInt") THEN q.kind := ObvStr.New("forall") ELSE q.kind := ObvStr.New("exists") END;
		b := Arg(e.args, 1);
		IF (b IS A.CallExpr) & (b(A.CallExpr).args.len = 2) & IsF(b(A.CallExpr).callee, "Implies") THEN
			q.domain := Conv(c, Arg(b(A.CallExpr).args, 0)); q.body := Conv(c, Arg(b(A.CallExpr).args, 1))
		ELSIF (b IS A.CallExpr) & (b(A.CallExpr).args.len = 2) & IsF(b(A.CallExpr).callee, "AllInt") & (q.kind^ = "forall")
			OR (b IS A.CallExpr) & (b(A.CallExpr).args.len = 2) & IsF(b(A.CallExpr).callee, "ExistsInt") & (q.kind^ = "exists") THEN
			b := Conv(c, b);
			IF b IS A.QuantExpr THEN
				inner := b(A.QuantExpr);
				FOR i := 0 TO inner.vars.len - 1 DO q.vars.Add(inner.vars.Get(i)) END;
				q.domain := inner.domain; q.body := inner.body
			ELSE NEW(t); t.value := TRUE; A.SetPos(t, e.line, e.col); q.domain := t; q.body := b
			END
		ELSE
			NEW(t); t.value := TRUE; A.SetPos(t, e.line, e.col); q.domain := t; q.body := Conv(c, b)
		END;
		RETURN q
	END Quant;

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
			ELSIF IsF(e.callee, "Packed") & (e.args.len = 1) THEN	(* PACKED(p): объект упакован (TASK.md 16) *)
				NEW(ce); ce^ := e^; ce.callee := A.NewIdent(ObvStr.New("PACKED"), e.callee.line, e.callee.col); ce.args := ConvList(c, e.args);
				RETURN ce
			ELSIF IsF(e.callee, "Disjoint") & (e.args.len = 2) THEN
				NEW(ce); ce^ := e^; ce.callee := A.NewIdent(ObvStr.New("DISJOINT"), e.callee.line, e.callee.col); ce.args := ConvList(c, e.args);
				RETURN ce
			ELSIF (IsF(e.callee, "ResultInt") OR IsF(e.callee, "ResultBool")) & (e.args.len = 0) THEN
				IF ~c.post THEN Fail("Formal: ResultInt/ResultBool are allowed only in Formal.Ensures", e.line, e.col) END;
				NEW(r); A.SetPos(r, e.line, e.col); RETURN r
			ELSIF (IsF(e.callee, "OldInt") OR IsF(e.callee, "OldBool") OR IsF(e.callee, "OldChar")) & (e.args.len = 1) THEN
				IF ~c.post & ~c.inv THEN Fail("Formal: OldInt/OldBool/OldChar are allowed only in Formal.Ensures and Formal.Invariant", e.line, e.col) END;
				NEW(o); o.inner := Conv(c, Arg(e.args, 0)); A.SetPos(o, e.line, e.col); RETURN o
			ELSIF IsF(e.callee, "AnyInt") & (e.args.len = 0) THEN
				n := NewNameS("fany"); AddUsed(c, n); RETURN A.NewIdent(n, e.line, e.col)
			ELSIF (IsF(e.callee, "IteInt") OR IsF(e.callee, "IteBool")) & (e.args.len = 3) THEN	(* условное выражение: ITE(c, a, b) *)
				RETURN ITE(Conv(c, Arg(e.args, 0)), Conv(c, Arg(e.args, 1)), Conv(c, Arg(e.args, 2)))
			ELSIF (IsF(e.callee, "AllInt") OR IsF(e.callee, "ExistsInt")) & (e.args.len = 2) THEN
				RETURN Quant(c, e)
			ELSIF (IsF(e.callee, "Perm") & (e.args.len = 4)) OR (IsF(e.callee, "Count") & (e.args.len = 4)) THEN
				(* перестановка и число вхождений (встроенные PERM/COUNT, TCB.md) *)
				IF IsF(e.callee, "Perm") THEN ce := NewCall("PERM", ConvList(c, e.args), e.line, e.col)
				ELSE ce := NewCall("COUNT", ConvList(c, e.args), e.line, e.col)
				END;
				RETURN ce
			ELSIF IsF(e.callee, "MemInt") & (e.args.len = 1) THEN	(* слово памяти по адресу: SYSTEM.GET(adr) спецификаций *)
				RETURN NewCall("SYSTEM.GET", ConvList(c, e.args), e.line, e.col)
			ELSIF (e.callee IS A.Ident) & (aliasN.Index(e.callee(A.Ident).name^) >= 0) THEN
				(* процедура с Formal.Reach("f")/Formal.ListLen("f"): встроенная Reach(x, y, f)/ListLen(x, y, f) *)
				k := aliasN.Index(e.callee(A.Ident).name^);
				ce := NewCall(aliasB.Get(k)^, ConvList(c, e.args), e.line, e.col);
				ce.args.Add(A.NewIdent(aliasF.Get(k), e.line, e.col));
				RETURN ce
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

	PROCEDURE SubstExpr* (e: A.Expr; names: A.Names; vals: A.List): A.Expr;
	(** копия e с заменой имён names -> vals (исходное дерево не меняется; ObvSema: переменные заглушки -> M.x) *)
	BEGIN
		RETURN Subst(e, names, vals)
	END SubstExpr;

	PROCEDURE FindLemma (callee: A.Expr): Lemma;
		VAR i: INTEGER; lm: Lemma;
	BEGIN
		IF ~(callee IS A.Ident) THEN RETURN NIL END;
		FOR i := 0 TO lemmas.len - 1 DO
			lm := lemmas.Get(i)(Lemma); IF lm.name^ = callee(A.Ident).name^ THEN RETURN lm END
		END;
		RETURN NIL
	END FindLemma;

	PROCEDURE HasText (s, pat: Str): BOOLEAN;
		VAR i, j, n, m: INTEGER;
	BEGIN
		n := ObvStr.Len(s^); m := ObvStr.Len(pat^);
		FOR i := 0 TO n - m DO
			j := 0; WHILE (j < m) & (s[i + j] = pat[j]) DO INC(j) END;
			IF j = m THEN RETURN TRUE END
		END;
		RETURN FALSE
	END HasText;

	PROCEDURE ImportedLemma (callee: A.Expr): Str;
	(* L.P — лемма импортного модуля: в заглушке R.def (каталоги --stubs) есть (*@ lemma: R_P(...): ... *) (ObvStubGen,
		открытая задача 6); результат — имя R_P (функция спецификаций клиента: тело леммы, ObvSema.StubLemmas), иначе NIL *)
		VAR n, a, real, dir, text, pat: Str; i, d, k: INTEGER; b: ObvStr.Builder; raw: ObvBuf.Buffer;
	BEGIN
		IF ~(callee IS A.Ident) OR (impAliases = NIL) OR (stubDirs = NIL) THEN RETURN NIL END;
		n := callee(A.Ident).name; k := 0; WHILE (n[k] # 0X) & (n[k] # ".") DO INC(k) END;
		IF n[k] # "." THEN RETURN NIL END;
		a := ObvStr.Sub(n^, 0, k); real := NIL;
		FOR i := 0 TO impAliases.len - 1 DO IF (impAliases.Get(i)^ = a^) & (impReals.Get(i)^ # "Formal") THEN real := impReals.Get(i) END END;
		IF real = NIL THEN RETURN NIL END;
		b := ObvStr.NewBuilder(); b.AddStr(real); b.Char("_"); b.AddStr(ObvStr.Sub(n^, k + 1, ObvStr.Len(n^) - k - 1)); pat := b.Done();
		b := ObvStr.NewBuilder(); b.Add("(*@ lemma: "); b.AddStr(pat); b.Char("("); text := b.Done();
		FOR d := 0 TO stubDirs.len - 1 DO
			dir := stubDirs.Get(d); k := ObvStr.Len(dir^);
			b := ObvStr.NewBuilder(); b.AddStr(dir); IF (k > 0) & (dir[k - 1] # "/") THEN b.Char("/") END; b.AddStr(real); b.Add(".def");
			raw := ObvBuf.New();
			IF ObvJsonIo.ReadFile(b.Done()^, raw) & HasText(ObvStr.Decode(raw, TRUE), text) THEN RETURN pat END
		END;
		RETURN NIL
	END ImportedLemma;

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
		IF s IS A.While THEN la := s(A.While).loopAnnotation
		ELSIF s IS A.For THEN la := s(A.For).loopAnnotation	(* FOR: только Invariant (o7, TASK.md 15) *)
		ELSE la := s(A.Repeat).loopAnnotation
		END;
		IF la = NIL THEN
			NEW(la); la.invariants := A.NewList(); la.variant := NIL; la.pureNoVariant := FALSE;
			IF s IS A.While THEN s(A.While).loopAnnotation := la
			ELSIF s IS A.For THEN s(A.For).loopAnnotation := la
			ELSE s(A.Repeat).loopAnnotation := la
			END
		END;
		RETURN la
	END LoopAnn;

	PROCEDURE^ Signature (pr: A.ProcDecl; b: ObvStr.Builder; types: BOOLEAN);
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

	PROCEDURE StrOf (e: A.Expr): Str;
	(* строковый (или однобуквенный) литерал; NIL — не литерал *)
		VAR s: ObvStr.Builder;
	BEGIN
		IF e IS A.StrLit THEN RETURN e(A.StrLit).value
		ELSIF e IS A.CharLit THEN s := ObvStr.NewBuilder(); s.Char(CHR(e(A.CharLit).value)); RETURN s.Done()
		END;
		RETURN NIL
	END StrOf;

	PROCEDURE NewPending (c: Ctx; callee: A.Expr; args: A.List; line, col: INTEGER): Pending;
		VAR p: Pending; n: Str; k: INTEGER;
	BEGIN
		NEW(p); p.c := c; p.e := Arg(args, 0); p.set := StrOf(Arg(args, 1)); p.line := line; p.col := col;
		n := callee(A.Ident).name; k := ObvStr.Len(alias^) + 1; p.kw := ObvStr.Sub(n^, k, ObvStr.Len(n^) - k);
		pending.Add(p); RETURN p
	END NewPending;

	PROCEDURE Block (c: Ctx; blk: ANYPTR; top, leading: BOOLEAN; loop: A.Stmt; out: A.List);
	(* содержимое блока: контракты — в процедуру/цикл, призрачный код — в out *)
		VAR body: A.List; j: INTEGER; x: ANYPTR; callee: A.Expr; args: A.List; e: A.Expr; la: A.LoopAnnotation;
			lm: Lemma; line, col: INTEGER; pk: A.Assert; r: Carried; sb: ObvStr.Builder; pend: Pending; iname: Str;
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
				ELSIF IsF(callee, "Shared") & (args.len = 1) THEN
					(* владение: разделяемый заём (&T) — параметр только читается, не сохраняется и не отдаётся *)
					IF ~(Arg(args, 0) IS A.Ident) OR ~IsParam(c.pr, Arg(args, 0)(A.Ident).name) THEN
						Fail("Formal.Shared expects a value parameter of the procedure", line, col); RETURN
					END;
					IF ~top THEN Fail("Formal.Shared is allowed only at the top level of a procedure body", line, col); RETURN END;
					shared.Add(Dot(c.pr.name, Arg(args, 0)(A.Ident).name))
				ELSIF IsF(callee, "Fresh") & (args.len = 1) THEN	(* владение: только время выполнения (снять отметку Give) *)
				ELSIF IsF(callee, "Linear") OR IsF(callee, "Owner") OR IsF(callee, "Range") OR IsF(callee, "ModuleInv") OR IsF(callee, "ModuleInvTrusted") OR IsF(callee, "DefaultModifies") THEN
					Fail("Formal.Linear/Formal.Owner/Formal.Range/Formal.ModuleInv/Formal.ModuleInvTrusted/Formal.DefaultModifies are allowed only in the first IF Formal.check block of the module body (module policy)", line, col); RETURN
				ELSIF IsF(callee, "InRange") THEN
					(* диапазоны (13.11): проверка во время выполнения; верификатору — обязательство (тег "range in: T",
						cond — значение; условие подставляет Ranges, когда политика модуля прочитана) *)
					IF (args.len # 2) OR ~(Arg(args, 0) IS A.StrLit) THEN
						Fail('Formal.InRange expects a type name string and a value: Formal.InRange("T", v)', line, col); RETURN
					END;
					NEW(pk); pk.cond := Arg(args, 1); pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, line, col);
					pk.tag := Dot(ObvStr.New("range in:"), Arg(args, 0)(A.StrLit).value); out.Add(pk); rngIn := TRUE
				ELSIF IsF(callee, "Requires") & (args.len = 1) THEN
					IF ~top THEN Fail("Formal.Requires is allowed only at the top level of a procedure body", line, col); RETURN END;
					ContractClause(c, "requires", Arg(args, 0), FALSE, line)
				ELSIF IsF(callee, "Ensures") & (args.len = 1) THEN
					IF ~top THEN Fail("Formal.Ensures is allowed only at the top level of a procedure body", line, col); RETURN END;
					ContractClause(c, "ensures", Arg(args, 0), TRUE, line)
				ELSIF (IsF(callee, "DefinitionInt") OR IsF(callee, "DefinitionBool")) & (args.len = 1) THEN
					(* явное определение функции-помощника (обычная функция без побочных эффектов): (*@ definition: F(x) = e *);
						верификатор проверяет, что код с ним согласен («code agrees with explicit definition») *)
					IF ~top OR (c.pr.returnType = NIL) THEN Fail("Formal.DefinitionInt/DefinitionBool are allowed only at the top level of a function procedure", line, col); RETURN END;
					sb := ObvStr.NewBuilder(); sb.Add("definition: "); Signature(c.pr, sb, FALSE); sb.Add(" = "); Text(Clause(c, Arg(args, 0), FALSE, FALSE), sb);
					c.pr.annotations.Add(A.NewAnnotation(sb.Done(), line, col))
				ELSIF IsF(callee, "NoCallback") & (args.len = 0) THEN
					(* процедура синхронно не зовёт чужой код (formal-module.md, раздел 17): (*@ nocallback *); проверяет ObvVc
						(CheckNoCallback), stubgen переносит в заглушку — клиент не проверяет инвариант перед вызовом *)
					IF ~top THEN Fail("Formal.NoCallback is allowed only at the top level of a procedure body", line, col); RETURN END;
					c.pr.annotations.Add(A.NewAnnotation(ObvStr.New("nocallback"), line, col));
					r := Carry(c.pr.name, "nocallback", line)
				ELSIF IsF(callee, "Modifies") & (args.len = 1) THEN
					IF ~(Arg(args, 0) IS A.StrLit) & ~(Arg(args, 0) IS A.CharLit) THEN
						Fail('Formal.Modifies expects a string literal ("g, p^.f, HEAP")', line, col); RETURN
					END;
					IF ~top THEN Fail("Formal.Modifies is allowed only at the top level of a procedure body", line, col); RETURN END;
					ModifiesClause(c, callee, args, line, col)
				ELSIF IsF(callee, "Invariant") & (args.len = 1) THEN
					IF (loop = NIL) OR ~leading THEN
						Fail("Formal.Invariant is allowed only in a block at the beginning of a WHILE/REPEAT/FOR body", line, col); RETURN
					END;
					la := LoopAnn(loop); c.inv := TRUE; e := Clause(c, Arg(args, 0), FALSE, FALSE); c.inv := FALSE; la.invariants.Add(e)
				ELSIF IsF(callee, "Decreases") & (args.len = 1) & top & (loop = NIL) THEN
					(* мера рекурсии процедуры (TASK.md 13.9): (*@ decreases: e *); несколько — лексикографический кортеж.
						В заглушки не переносится: цикл вызовов не выходит за модуль (импорт ацикличен) *)
					c.pr.annotations.Add(ClauseText("decreases", Clause(c, Arg(args, 0), FALSE, TRUE)))
				ELSIF IsF(callee, "Decreases") & (args.len = 1) THEN
					IF (loop = NIL) OR ~leading OR (loop IS A.For) THEN
						Fail("Formal.Decreases is allowed only at the top level of a procedure body, at the beginning of a WHILE/REPEAT body or in a Formal.Pure procedure", line, col);
						RETURN
					END;
					la := LoopAnn(loop);
					IF la.variant # NIL THEN Fail("Formal: a loop has more than one Formal.Decreases", line, col); RETURN END;
					la.variant := Clause(c, Arg(args, 0), FALSE, FALSE); la.variantLine := line; la.variantCol := col
				ELSIF (IsF(callee, "Unpack") OR IsF(callee, "Pack")) & (args.len = 1) THEN
					(* окно распаковки записи с инвариантом (13.5): призрачный ASSERT с меткой unpack/pack, cond — обозначение
						переменной (не условие); его разбирает ObvVc (ExecBlock/ExecStmt) *)
					IF ~(Arg(args, 0) IS A.Ident) & ~((Arg(args, 0) IS A.Deref) & (Arg(args, 0)(A.Deref).base IS A.Ident)) THEN
						Fail("Formal.Unpack/Formal.Pack expect a variable name (a record variable with a type invariant) or p^ (an object with a packed object invariant)", line, col); RETURN
					END;
					NEW(pk); pk.cond := Arg(args, 0); pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, line, col);
					IF Arg(args, 0) IS A.Deref THEN	(* объект в куче (TASK.md 16): окно над p^ *)
						IF IsF(callee, "Unpack") THEN pk.tag := ObvStr.New("unpackobj") ELSE pk.tag := ObvStr.New("packobj") END
					ELSIF IsF(callee, "Unpack") THEN pk.tag := ObvStr.New("unpack") ELSE pk.tag := ObvStr.New("pack") END;
					out.Add(pk)
				ELSIF IsF(callee, "Contract") & (args.len = 0) & c.spec & top & leading THEN	(* метка процедуры-контракта *)
				ELSIF (IsF(callee, "In") OR IsF(callee, "To") OR IsF(callee, "Msg") OR IsF(callee, "Send") OR IsF(callee, "Recv")) & (args.len = 2) THEN
					(* машины состояний (TASK.md 16.1/16.2, docs/discussion/state-machines.md): F.In(e, "s1 s2") — requires e IN S,
						F.To(e, "s1 s2") — ensures e IN S и ребро old(e) -> e, F.Msg/Send/Recv(e, "M") — шаг по сообщению M;
						разбор — в Finish (Machines), когда прочитаны Formal.States/Formal.Transition политики *)
					IF ~top THEN Fail("Formal.In/To/Msg/Send/Recv are allowed only at the top level of a procedure body", line, col); RETURN END;
					IF ~(Arg(args, 1) IS A.StrLit) & ~(Arg(args, 1) IS A.CharLit) THEN
						Fail('Formal.In/To/Msg/Send/Recv expect a state expression and a string literal: Formal.In(e, "open closed")', line, col); RETURN
					END;
					pend := NewPending(c, callee, args, line, col)
				ELSIF (IsF(callee, "RefinesStep") OR IsF(callee, "RefinesIf") OR IsF(callee, "RefinesPremise")) & (args.len >= 1) THEN
					(* 16.4 между модулями: F.RefinesStep("P", e1, ...) — шаг P абстрактной машины с параметрами e1... (значения на входе)
						разрешён этой процедуре; F.RefinesIf(c) — допущение окружения на входе; F.RefinesPremise(c) — c следует из
						SystemInv абстрактной машины и RefinesIf (отдельное обязательство "machine: refines premise of P") *)
					IF ~top THEN Fail("Formal.RefinesStep/RefinesIf/RefinesPremise are allowed only at the top level of a procedure body", line, col); RETURN END;
					IF IsF(callee, "RefinesStep") THEN
						IF StrOf(Arg(args, 0)) = NIL THEN Fail('Formal.RefinesStep expects a step name and its arguments: Formal.RefinesStep("P", e1, e2)', line, col); RETURN END;
						rsProc.Add(c.pr.name); rsStep.Add(StrOf(Arg(args, 0))); rsArgs.Add(args)
					ELSIF args.len # 1 THEN Fail("Formal.RefinesIf/RefinesPremise expect one boolean expression", line, col); RETURN
					ELSIF IsF(callee, "RefinesIf") THEN
						IF riProc.Index(c.pr.name^) >= 0 THEN Fail("Formal.RefinesIf: a second assumption in the procedure", line, col); RETURN END;
						riProc.Add(c.pr.name); riE.Add(Arg(args, 0))
					ELSE
						IF rpProc.Index(c.pr.name^) >= 0 THEN Fail("Formal.RefinesPremise: a second premise in the procedure", line, col); RETURN END;
						rpProc.Add(c.pr.name); rpE.Add(Arg(args, 0))
					END
				ELSIF IsF(callee, "Step") & (args.len = 0) THEN
					(* шаг системы (16.3): процедура меняет переменные Formal.SystemState *)
					IF ~top OR ~c.pr.exported THEN Fail("Formal.Step is allowed only at the top level of an exported procedure", line, col); RETURN END;
					steps.Add(c.pr.name)
				ELSIF IsF(callee, "States") OR IsF(callee, "Transition") OR IsF(callee, "SystemState") OR IsF(callee, "SystemInv")
					OR IsF(callee, "Refines") OR IsF(callee, "RefinesInit") OR IsF(callee, "RefinesModule") OR IsF(callee, "AbsVar") OR IsF(callee, "AbsHidden")
					OR IsF(callee, "StateField") OR IsF(callee, "Tells") OR IsF(callee, "Protocol")
					OR IsF(callee, "Eventually") OR IsF(callee, "Progress") OR IsF(callee, "Fair") OR IsF(callee, "LeadsTo") OR IsF(callee, "FairAt") THEN
					Fail("Formal.States/Transition/SystemState/SystemInv/Refines/RefinesInit/RefinesModule/AbsVar are allowed only in the first IF Formal.check block of the module body (module policy)", line, col); RETURN
				ELSIF IsFQual(callee) THEN
					FailN("Formal: ", callee(A.Ident).name, " is not allowed here", line, col); RETURN
				ELSE
					lm := FindLemma(callee); iname := NIL; IF lm = NIL THEN iname := ImportedLemma(callee) END;
					IF iname # NIL THEN	(* экземпляр леммы импортного модуля: допущение R_P(args) — формула леммы (гипотезы -> заключение) *)
						NEW(pk); pk.cond := Clause(c, NewCall(iname^, args, line, col), FALSE, FALSE); pk.trap := NIL; pk.tag := ObvStr.New("check");
						pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, line, col); out.Add(pk)
					ELSIF lm = NIL THEN
						Fail("Formal: only Formal.* calls, lemma calls and ghost assignments are allowed in IF Formal.check", line, col);
						RETURN
					ELSE Instance(c, lm, args, line, col, out)
					END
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
				| s: A.For DO s.body := Body(c, s.body, FALSE, s)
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
		(* локальные — только связанные переменные Formal.AllInt/Formal.ExistsInt (иначе имя в определении не связано: ошибка Sema) *)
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
			f: A.Expr; lm: Lemma; i: INTEGER; r: Carried;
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
		r := Carry(pr.name, "lemma", pr.line); IF lean.len > 0 THEN r.ann.Add(blocks.Get(blocks.len - 2)) ELSE r.ann.Add(blocks.Get(blocks.len - 1)) END; r.exprs.Add(f);	(* для ObvStubGen: лемма в заглушке (открытая задача 6) *)
		FOR i := 0 TO pr.params.len - 1 DO r.params.Add(pr.params.Get(i)(A.Param).name) END;
		NEW(lm); lm.name := pr.name; lm.ens := Conj(ens); lm.req := NIL; IF req.len > 0 THEN lm.req := Conj(req) END;
		lm.params := A.NewNames();
		FOR i := 0 TO pr.params.len - 1 DO lm.params.Add(pr.params.Get(i)(A.Param).name) END;
		lemmas.Add(lm);
		removed.Add(pr.name)
	END LemmaProc;

	PROCEDURE ObjInvProc (c: Ctx; pr: A.ProcDecl; body: A.List);
	(* PROCEDURE Name(self: T): BOOLEAN с Formal.ObjectInv — (*@ object invariant T: P *) (TCB.md, объекты): тело — как у Pure *)
		VAR b: ObvStr.Builder; def: A.Expr; prm: A.Param; blk: A.List; j: INTEGER; callee: A.Expr; args: A.List;
	BEGIN
		IF (pr.params.len # 1) OR (pr.returnType = NIL) THEN
			Fail("Formal.ObjectInv: an object invariant is PROCEDURE Name(self: T): BOOLEAN, T a pointer type of this module", pr.line, pr.col); RETURN
		END;
		prm := pr.params.Get(0)(A.Param);
		IF (prm.name^ # "self") OR prm.byVar OR ~(prm.type IS A.NamedType) THEN
			Fail("Formal.ObjectInv: the only parameter is a value parameter self of a named pointer type", prm.line, prm.col); RETURN
		END;
		blk := BlockBody(body.Get(0));
		FOR j := 0 TO blk.len - 1 DO
			IF ~(CallOf(blk.Get(j), callee, args) & (IsF(callee, "ObjectInv") OR IsF(callee, "PackedObjectInv"))) THEN
				Fail("Formal.ObjectInv: the leading block may contain only Formal.ObjectInv (or Formal.PackedObjectInv)", blk.Get(j)(A.Node).line, blk.Get(j)(A.Node).col); RETURN
			END
		END;
		def := PureExpr(c, Rest(body, 1, NIL), pr.line, pr.col); IF err # NIL THEN RETURN END;
		b := ObvStr.NewBuilder(); IF Marker(body, "PackedObjectInv") THEN b.Add("packed ") END; b.Add("object invariant "); b.AddStr(prm.type(A.NamedType).name); b.Add(": "); Text(def, b);
		objInvs.Add(A.NewAnnotation(b.Done(), pr.line, 1));
		removed.Add(pr.name)
	END ObjInvProc;

	PROCEDURE AliasProc (pr: A.ProcDecl; body: A.List);
	(* процедура с Formal.Reach("f") (BOOLEAN) или Formal.ListLen("f") (INTEGER) и двумя параметрами-указателями:
		её вызовы в контрактах — встроенные Reach(x, y, f)/ListLen(x, y, f); тело не важно (заглушка для компилятора) *)
		VAR blk: A.List; callee: A.Expr; args: A.List;
	BEGIN
		blk := BlockBody(body.Get(0));
		IF (blk.len # 1) OR ~CallOf(blk.Get(0), callee, args) OR (args.len # 1) OR ~(Arg(args, 0) IS A.StrLit) THEN
			Fail('Formal.Reach/Formal.ListLen: the leading block is only Formal.Reach("field") or Formal.ListLen("field")', pr.line, pr.col); RETURN
		END;
		IF (pr.params.len # 2) OR (pr.returnType = NIL) THEN
			Fail("Formal.Reach/Formal.ListLen: the procedure has two pointer parameters (x, y) and a result", pr.line, pr.col); RETURN
		END;
		aliasN.Add(pr.name);
		IF IsF(callee, "Reach") THEN aliasB.Add(ObvStr.New("Reach")) ELSE aliasB.Add(ObvStr.New("ListLen")) END;
		aliasF.Add(Arg(args, 0)(A.StrLit).value);
		removed.Add(pr.name)
	END AliasProc;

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
		IF Marker(body, "TypeInv") THEN
			(* процедура инварианта записи PROCEDURE P(VAR x: T) из ASSERT (formal-module.md, раздел 13): (*@ invariant: P *) у типа T *)
			IF ~top OR (pr.params.len # 1) OR ~pr.params.Get(0)(A.Param).byVar OR ~(pr.params.Get(0)(A.Param).type IS A.NamedType) OR (pr.returnType # NIL) THEN
				Fail("Formal.TypeInv: a type invariant is a module-level PROCEDURE P(VAR x: T) of ASSERTs, T a record type", pr.line, pr.col); RETURN
			END;
			IF (BlockBody(body.Get(0)).len # 1) THEN Fail("Formal.TypeInv: the leading block is only Formal.TypeInv", pr.line, pr.col); RETURN END;
			tinvT.Add(pr.params.Get(0)(A.Param).type(A.NamedType).name); tinvP.Add(pr.name);
			body := Rest(body, 1, NIL);
			RETURN
		END;
		IF Marker(body, "ObjectInv") OR Marker(body, "PackedObjectInv") OR Marker(body, "Reach") OR Marker(body, "ListLen") THEN
			IF ~top THEN Fail("Formal: object invariants and Reach/ListLen procedures must be declared at module level", pr.line, pr.col); RETURN END;
			IF Marker(body, "ObjectInv") OR Marker(body, "PackedObjectInv") THEN ObjInvProc(c, pr, body) ELSE AliasProc(pr, body) END;
			RETURN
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

	PROCEDURE Unaware (n: Str): BOOLEAN;
	(* n = "L.P" / "L.T_M": модуль L импортный, его .def без аннотаций ownership: (не Formal, не SYSTEM) — консервативно:
		линейный аргумент может быть сохранён, вызов забирает его *)
		VAR j, k: INTEGER; a, r: Str;
	BEGIN
		j := 0; WHILE (n[j] # 0X) & (n[j] # ".") DO INC(j) END;
		IF n[j] # "." THEN RETURN FALSE END;
		a := ObvStr.Sub(n^, 0, j);
		IF (ownMod.importAliases = NIL) OR (ownMod.importReals = NIL) THEN RETURN FALSE END;
		k := ownMod.importAliases.Index(a^); IF k < 0 THEN RETURN FALSE END;
		r := ownMod.importReals.Get(k);
		RETURN (r^ # "Formal") & (r^ # "SYSTEM") & (ownAware.Index(a^) < 0)
	END Unaware;

	PROCEDURE TakesC (pd: A.ProcDecl; n: Str; i: INTEGER): BOOLEAN;
		VAR s: ObvStr.Builder;
	BEGIN
		IF pd # NIL THEN RETURN Takes(pd, i) END;
		IF n = NIL THEN RETURN FALSE END;
		s := ObvStr.NewBuilder(); s.AddStr(n); s.Char("#"); s.Int(i);
		RETURN (impTakes.Index(s.Done()^) >= 0) OR Unaware(n)
	END TakesC;

	PROCEDURE SharedC (pd: A.ProcDecl; n: Str; i: INTEGER): BOOLEAN;
	(* параметр i вызываемой — разделяемый заём *)
		VAR s: ObvStr.Builder;
	BEGIN
		IF pd # NIL THEN
			RETURN (i < pd.params.len) & (shared.Index(Dot(pd.name, pd.params.Get(i)(A.Param).name)^) >= 0)
		END;
		IF n = NIL THEN RETURN FALSE END;
		s := ObvStr.NewBuilder(); s.AddStr(n); s.Char("#"); s.Int(i); RETURN impShared.Index(s.Done()^) >= 0
	END SharedC;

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
		FOR i := 0 TO gives.len - 1 DO
			takes.Add(gives.Get(i));
			IF shared.Index(gives.Get(i)^) >= 0 THEN FailN("Formal.Shared and Formal.Give on the same parameter ", gives.Get(i), "", m.line, m.col) END
		END;
		REPEAT
			changed := FALSE;
			FOR i := 0 TO m.procs.len - 1 DO
				pd := m.procs.Get(i)(A.ProcDecl);
				FOR k := 0 TO pd.params.len - 1 DO
					prm := pd.params.Get(k)(A.Param); key := Dot(pd.name, prm.name);
					IF ~prm.byVar & ~prm.inMode & IsLin(TName(prm.type)) & (takes.Index(key^) < 0) & (shared.Index(key^) < 0)
						& MovesL(pd, pd.body, prm.name) THEN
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

	PROCEDURE RoRoot (pr: A.ProcDecl; e: A.Expr): Str;
	(* e — обозначение через отслеживаемую x (x.f, x^, x.a[i], x(T).f; не сама x) при разделяемых займах в процедуре: x *)
		VAR b: A.Expr;
	BEGIN
		IF ~ownRo OR (e = NIL) THEN RETURN NIL END;
		b := e;
		LOOP
			IF b IS A.Field THEN b := b(A.Field).base
			ELSIF b IS A.Index THEN b := b(A.Index).base
			ELSIF b IS A.Deref THEN b := b(A.Deref).base
			ELSIF b IS A.TypeGuard THEN b := b(A.TypeGuard).base
			ELSE EXIT
			END
		END;
		IF (b # e) & (b IS A.Ident) & Tracked(pr, b(A.Ident).name) THEN RETURN b(A.Ident).name END;
		RETURN NIL
	END RoRoot;

	PROCEDURE NotRo (x: Str; line, col: INTEGER): A.Expr;
	BEGIN
		RETURN A.NewUnOp(ObvStr.New("~"), GId(x, "__ro", line, col), line, col)
	END NotRo;

	PROCEDURE WriteThrough (pr: A.ProcDecl; target: A.Expr; out: A.List);
	(* запись в target: через разделяемый заём — FAIL *)
		VAR x: Str;
	BEGIN
		x := RoRoot(pr, target);
		IF x # NIL THEN GChk(NotRo(x, target.line, target.col), "write through the shared borrow ", x, "", out, target.line, target.col) END
	END WriteThrough;

	PROCEDURE Borrows (pr: A.ProcDecl; callee: A.Expr; args: A.List; pre: A.List; line, col: INTEGER);
	(* займы вызова (&mut / &T): разделяемый заём нельзя передать как исключительный и писать через него (VAR-аргумент,
		NEW/INC/DEC/INCL/EXCL); два линейных аргумента (с приёмником) — один объект только если оба параметра разделяемые *)
		VAR i, j, off, ki, kj: INTEGER; pd: A.ProcDecl; nm, cn: Str; eff: A.List; a, b, cond, c2: A.Expr; known: BOOLEAN;
			nl: A.NilLit;
	BEGIN
		(* eff — фактические с приёмником (off = 1: приёмник — формальный 0): индекс формального для eff[i] — i *)
		nm := Callee(pr, callee, pd, off); eff := A.NewList();
		IF (off = 1) & (callee IS A.Field) THEN
			a := callee(A.Field).base; IF a IS A.Deref THEN a := a(A.Deref).base END; eff.Add(a)
		END;
		FOR i := 0 TO args.len - 1 DO eff.Add(args.Get(i)) END;
		off := 0;
		cn := NIL; IF callee IS A.Ident THEN cn := callee(A.Ident).name END;
		(* вызываемая — процедура (своя, импортная, процедурная переменная), не встроенная *)
		known := (pd # NIL) OR (nm # NIL) OR ~(callee IS A.Ident) OR (DeclType(pr, cn, ki) # NIL);
		FOR i := 0 TO eff.len - 1 DO
			a := eff.Get(i)(A.Expr);
			IF ownRo THEN
				IF (a IS A.Ident) & Tracked(pr, a(A.Ident).name) THEN
					IF known & ~TakesC(pd, nm, i + off) & ~SharedC(pd, nm, i + off) THEN
						GChk(NotRo(a(A.Ident).name, a.line, a.col), "", a(A.Ident).name, " is a shared borrow and is passed as a mutable borrow", pre, a.line, a.col)
					END
				ELSIF (cn # NIL) & (i = 0) & ((cn^ = "NEW") OR (cn^ = "INC") OR (cn^ = "DEC") OR (cn^ = "INCL") OR (cn^ = "EXCL")) THEN
					WriteThrough(pr, a, pre)
				ELSIF (pd # NIL) & (i + off < pd.params.len) & pd.params.Get(i + off)(A.Param).byVar THEN
					WriteThrough(pr, a, pre)
				END
			END
		END;
		IF (pd = NIL) & (nm = NIL) THEN RETURN END;
		FOR i := 0 TO eff.len - 1 DO
			a := eff.Get(i)(A.Expr); ki := ValKind(pr, a);
			IF (ki = 1) OR (ki = 2) THEN
				FOR j := i + 1 TO eff.len - 1 DO
					b := eff.Get(j)(A.Expr); kj := ValKind(pr, b);
					IF ((kj = 1) OR (kj = 2)) & ~(SharedC(pd, nm, i + off) & SharedC(pd, nm, j + off)) THEN
						IF (ki = 1) & (kj = 1) & (a(A.Ident).name^ = b(A.Ident).name^) THEN
							GChk(BoolL(FALSE, a.line, a.col), "", a(A.Ident).name, " is passed twice to one call (two borrows of one object, not both shared)", pre, b.line, b.col)
						ELSE
							cond := A.NewBinOp(ObvStr.New("#"), a, b, b.line, b.col);
							NEW(nl); A.SetPos(nl, b.line, b.col);
							c2 := A.NewBinOp(ObvStr.New("="), a, nl, b.line, b.col);
							cond := A.NewBinOp(ObvStr.New("OR"), cond, c2, b.line, b.col);
							IF (ki = 1) & (kj = 1) THEN
								c2 := A.NewBinOp(ObvStr.New("&"), GId(a(A.Ident).name, "__mov", b.line, b.col), GId(b(A.Ident).name, "__mov", b.line, b.col), b.line, b.col);
								cond := A.NewBinOp(ObvStr.New("OR"), c2, cond, b.line, b.col)
							END;
							GChk(cond, "two arguments of one call may be the same object (two borrows, not both shared)", NIL, "", pre, b.line, b.col)
						END
					END
				END
			END
		END
	END Borrows;

	PROCEDURE GivesArgs (pr: A.ProcDecl; callee: A.Expr; args: A.List; pre, post: A.List; line, col: INTEGER);
	(* аргументы вызова: в забираемый параметр — только владеющая живая ссылка; после вызова она мертва *)
		VAR i, off, k: INTEGER; pd: A.ProcDecl; a: A.Expr; nm: Str;
	BEGIN
		Borrows(pr, callee, args, pre, line, col);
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
					IF ownRo THEN GSet(t, "__ro", GId(x, "__ro", line, col), out, line, col) END;
					NEW(ifs); ifs.branches := A.NewList(); ifs.elseBody := A.NewList(); A.SetPos(ifs, line, col);
					NEW(br); br.cond := GId(x, "__mov", line, col); br.body := A.NewList(); ifs.branches.Add(br);
					GSet(x, "__live", BoolL(FALSE, line, col), br.body, line, col); out.Add(ifs);
					GSet(t, "__live", BoolL(TRUE, line, col), out, line, col)
				END
			ELSE
				GSet(t, "__live", BoolL(TRUE, line, col), out, line, col);
				GSet(t, "__mov", BoolL(k # 2, line, col), out, line, col);
				IF ownRo THEN GSet(t, "__ro", BoolL(FALSE, line, col), out, line, col) END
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
				IF v # NIL THEN One("__live"); One("__mov"); IF ownRo THEN One("__ro") END END
			END
		END;
		FOR i := 0 TO pr.params.len - 1 DO
			IF Tracked(pr, pr.params.Get(i)(A.Param).name) THEN
				NEW(v); v.name := pr.params.Get(i)(A.Param).name; One("__live"); One("__mov"); IF ownRo THEN One("__ro") END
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
			IF ~(s.target IS A.Ident) THEN UsesE(pr, s.target, seen, out); WriteThrough(pr, s.target, out) END;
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
				IF ownRo THEN GSet(s.args.Get(0)(A.Ident).name, "__ro", BoolL(FALSE, line, col), out, line, col) END;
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

	PROCEDURE IsShared (pr: A.ProcDecl; n: Str): BOOLEAN;
	BEGIN
		RETURN shared.Index(Dot(pr.name, n)^) >= 0
	END IsShared;

	PROCEDURE OwnProc (pr: A.ProcDecl);
		VAR i, k, nk: INTEGER; n, m: Str; tracked: A.Names; init, body: A.List; v: A.VarDecl; nt: A.NamedType; line, col: INTEGER;
			fact: A.Assert; nl: A.NilLit; j: INTEGER;
	BEGIN
		tracked := A.NewNames(); ownRo := FALSE;
		FOR i := 0 TO pr.params.len - 1 DO
			n := pr.params.Get(i)(A.Param).name;
			IF Tracked(pr, n) THEN tracked.Add(n); IF IsShared(pr, n) THEN ownRo := TRUE END END
		END;
		FOR i := 0 TO pr.vars.len - 1 DO n := pr.vars.Get(i)(A.VarDecl).name; IF Tracked(pr, n) THEN tracked.Add(n) END END;
		line := pr.line; col := pr.col;
		nk := 3; IF ownRo THEN nk := 5 END;
		FOR i := 0 TO tracked.len - 1 DO
			FOR k := 0 TO nk DO
				NEW(v); A.SetPos(v, line, col); v.exported := FALSE; v.writable := FALSE;
				CASE k OF 0: v.name := Suf(tracked.Get(i), "__live") | 1: v.name := Suf(tracked.Get(i), "__mov")
				| 2: v.name := Suf(tracked.Get(i), "__live__0") | 3: v.name := Suf(tracked.Get(i), "__mov__0")
				| 4: v.name := Suf(tracked.Get(i), "__ro") | 5: v.name := Suf(tracked.Get(i), "__ro__0")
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
		(* разделяемый параметр (Formal.Shared): заём (x__mov = FALSE: не отдать, не переместить, не вернуть) только для
			чтения (x__ro); с другим линейным параметром, если не оба разделяемые, — разные объекты (вызывающий доказал) *)
		FOR k := 0 TO tracked.len - 1 DO
			n := tracked.Get(k);
			GSet(n, "__live", BoolL(TRUE, line, col), init, line, col);
			GSet(n, "__mov", BoolL(~IsShared(pr, n), line, col), init, line, col);
			IF ownRo THEN GSet(n, "__ro", BoolL(IsShared(pr, n), line, col), init, line, col) END;
			ClearOrig(n, init, line, col)
		END;
		IF ownRo THEN
			FOR k := 0 TO pr.params.len - 1 DO
				n := pr.params.Get(k)(A.Param).name;
				FOR j := k + 1 TO pr.params.len - 1 DO
					m := pr.params.Get(j)(A.Param).name;
					IF Tracked(pr, n) & Tracked(pr, m) & (IsShared(pr, n) # IsShared(pr, m)) THEN
						NEW(nl); A.SetPos(nl, line, col);
						NEW(fact); fact.trap := NIL; fact.ghost := TRUE; fact.code := 0; A.SetPos(fact, line, col);
						fact.cond := A.NewBinOp(ObvStr.New("OR"), A.NewBinOp(ObvStr.New("#"), A.NewIdent(n, line, col), A.NewIdent(m, line, col), line, col),
							A.NewBinOp(ObvStr.New("="), A.NewIdent(n, line, col), nl, line, col), line, col);
						fact.tag := ObvStr.New("ownership-fact: shared and mutable borrow parameters are distinct"); init.Add(fact)
					END
				END
			END
		END;
		WHILE i < body.len DO init.Add(body.Get(i)); INC(i) END;
		pr.body := init; ownRo := FALSE
	END OwnProc;


	(* --- диапазоны (TASK.md 13.11, formal-module.md раздел 16) ------------------------------------------------
		Formal.Range("T", lo, hi) в политике модуля: T — синоним целого типа. По ОБЪЯВЛЕННОМУ типу: параметр T —
		requires (вызывающий доказывает; VAR — ещё ensures), результат T — ensures (проверка RETURN, факт у
		вызывающего); запись в переменную, поле, элемент массива T (присваивание, INC/DEC, переменная FOR, VAR-аргумент
		процедуре, чей формальный не T) — призрачная проверка "range: ..." (обязательство, затем допущение); чтение
		глобальной, поля, элемента T — допущение "range-fact: ..." перед оператором; локальные и параметры T, которые
		меняет цикл, — неявный инвариант цикла (локальная — если ей уже было присваивание раньше по тексту). *)

	PROCEDURE RngIdx (t: A.TypeExpr): INTEGER;
	(* номер диапазона объявленного типа t (через синонимы модуля), -1 — нет *)
		VAR k, n, guard: INTEGER; found: BOOLEAN;
	BEGIN
		guard := 0;
		WHILE (t # NIL) & (t IS A.NamedType) & (guard < 32) DO
			k := rngT.Index(t(A.NamedType).name^); IF k >= 0 THEN RETURN k END;
			found := FALSE; n := 0;
			WHILE ~found & (rngMod # NIL) & (n < rngMod.types.len) DO
				IF rngMod.types.Get(n)(A.TypeDecl).name^ = t(A.NamedType).name^ THEN found := TRUE; t := rngMod.types.Get(n)(A.TypeDecl).type END;
				INC(n)
			END;
			IF ~found THEN RETURN -1 END;
			INC(guard)
		END;
		RETURN -1
	END RngIdx;

	PROCEDURE RngRes (t: A.TypeExpr): A.TypeExpr;
	(* синонимы типов модуля раскрыты *)
		VAR n, guard: INTEGER; found: BOOLEAN;
	BEGIN
		guard := 0;
		WHILE (t # NIL) & (t IS A.NamedType) & (guard < 32) DO
			found := FALSE; n := 0;
			WHILE ~found & (n < rngMod.types.len) DO
				IF rngMod.types.Get(n)(A.TypeDecl).name^ = t(A.NamedType).name^ THEN found := TRUE; t := rngMod.types.Get(n)(A.TypeDecl).type END;
				INC(n)
			END;
			IF ~found THEN RETURN t END;
			INC(guard)
		END;
		RETURN t
	END RngRes;

	PROCEDURE RngVar (n: Str; OUT kind: INTEGER): A.TypeExpr;
	(* объявленный тип имени: kind 1 — локальная, 2 — параметр, 4 — глобальная, 0 — нет *)
		VAR i: INTEGER; pr: A.ProcDecl; p: A.Param; v: A.VarDecl;
	BEGIN
		kind := 0;
		FOR i := 0 TO rngScopes.len - 1 DO
			pr := rngScopes.Get(i)(A.ProcDecl);
			p := FindPar(pr, n); IF p # NIL THEN kind := 2; RETURN p.type END;
			v := FindVar(pr.vars, n); IF v # NIL THEN kind := 1; RETURN v.type END
		END;
		v := FindVar(rngMod.vars, n); IF v # NIL THEN kind := 4; RETURN v.type END;
		RETURN NIL
	END RngVar;

	PROCEDURE^ RngType (e: A.Expr): A.TypeExpr;

	PROCEDURE RngImp (tn: Str; IN sep: ARRAY OF CHAR; f: Str): A.TypeExpr;
	(* поле f (sep = ".") или элемент (sep = "[]") импортного типа tn = "L.T" с диапазонным типом (*@ range-field *) *)
		VAR b: ObvStr.Builder; k: INTEGER; nt: A.NamedType;
	BEGIN
		IF ~HasDot(tn) THEN RETURN NIL END;
		b := ObvStr.NewBuilder(); b.AddStr(tn); b.Add(sep); IF f # NIL THEN b.AddStr(f) END;
		k := rngFK.Index(b.Done()^); IF k < 0 THEN RETURN NIL END;
		NEW(nt); nt.name := rngFT.Get(k); RETURN nt
	END RngImp;

	PROCEDURE RngField (t: A.TypeExpr; n: Str): A.TypeExpr;
		VAR i, guard: INTEGER; nt: A.NamedType; f: A.FieldDecl;
	BEGIN
		guard := 0;
		WHILE guard < 16 DO
			t := RngRes(t); IF (t # NIL) & (t IS A.PointerType) THEN t := RngRes(t(A.PointerType).target) END;
			IF (t # NIL) & (t IS A.NamedType) THEN RETURN RngImp(t(A.NamedType).name, ".", n) END;	(* импортный тип: (*@ range-field *) *)
			IF (t = NIL) OR ~(t IS A.RecordType) THEN RETURN NIL END;
			FOR i := 0 TO t(A.RecordType).fields.len - 1 DO
				f := t(A.RecordType).fields.Get(i)(A.FieldDecl); IF f.name^ = n^ THEN RETURN f.type END
			END;
			IF t(A.RecordType).base = NIL THEN RETURN NIL END;
			NEW(nt); nt.name := t(A.RecordType).base; t := nt; INC(guard)
		END;
		RETURN NIL
	END RngField;

	PROCEDURE RngType (e: A.Expr): A.TypeExpr;
	(* объявленный тип обозначения e (NIL — неизвестен) *)
		VAR k, i: INTEGER; t: A.TypeExpr; at: A.ArrayType; nt: A.NamedType;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Ident DO RETURN RngVar(e.name, k)
		| e: A.Field DO RETURN RngField(RngType(e.base), e.name)
		| e: A.Deref DO
			t := RngRes(RngType(e.base)); IF (t # NIL) & (t IS A.PointerType) THEN RETURN t(A.PointerType).target END;
			IF (t # NIL) & (t IS A.NamedType) & HasDot(t(A.NamedType).name) THEN RETURN t END;	(* L.P^: поля — под именем L.P *)
			RETURN NIL
		| e: A.TypeGuard DO NEW(nt); nt.name := e.typeName; RETURN nt
		| e: A.Index DO
			t := RngRes(RngType(e.base)); IF (t # NIL) & (t IS A.PointerType) THEN t := RngRes(t(A.PointerType).target) END;
			IF (t # NIL) & (t IS A.NamedType) THEN RETURN RngImp(t(A.NamedType).name, "[]", NIL) END;
			IF (t = NIL) OR ~(t IS A.ArrayType) THEN RETURN NIL END;
			IF t(A.ArrayType).lengths.len <= 1 THEN RETURN t(A.ArrayType).elem END;
			NEW(at); at.elem := t(A.ArrayType).elem; at.lengths := A.NewList();
			FOR i := 1 TO t(A.ArrayType).lengths.len - 1 DO at.lengths.Add(t(A.ArrayType).lengths.Get(i)) END;
			RETURN at
		ELSE RETURN NIL
		END
	END RngType;

	PROCEDURE IntL (v: LONGINT; line, col: INTEGER): A.IntLit;
		VAR l: A.IntLit;
	BEGIN
		NEW(l); l.value := v; A.SetPos(l, line, col); RETURN l
	END IntL;

	PROCEDURE RngCond (e: A.Expr; k: INTEGER): A.Expr;
	(* (lo <= e) & (e <= hi) *)
	BEGIN
		RETURN A.NewBinOp(ObvStr.New("&"),
			A.NewBinOp(ObvStr.New("<="), IntL(rngLo[k], e.line, e.col), e, e.line, e.col),
			A.NewBinOp(ObvStr.New("<="), e, IntL(rngHi[k], e.line, e.col), e.line, e.col), e.line, e.col)
	END RngCond;

	PROCEDURE RngAssert (e: A.Expr; k: INTEGER; fact: BOOLEAN; out: A.List; line, col: INTEGER);
	(* призрачная проверка "range: e in T [lo, hi]" или допущение "range-fact: ..." *)
		VAR a: A.Assert; b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); IF fact THEN b.Add("range-fact: ") ELSE b.Add("range: ") END;
		Text(e, b); b.Add(" in "); b.AddStr(rngT.Get(k)); b.Add(" ["); b.Int(rngLo[k]); b.Add(", "); b.Int(rngHi[k]); b.Char("]");
		NEW(a); a.cond := RngCond(e, k); a.trap := NIL; a.ghost := TRUE; a.code := 0; a.tag := b.Done(); A.SetPos(a, line, col); out.Add(a)
	END RngAssert;

	PROCEDURE HasCallE (e: A.Expr): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.CallExpr DO RETURN TRUE
		| e: A.Field DO RETURN HasCallE(e.base)
		| e: A.Deref DO RETURN HasCallE(e.base)
		| e: A.TypeGuard DO RETURN HasCallE(e.base)
		| e: A.Index DO RETURN HasCallE(e.base) OR HasCallE(e.index)
		| e: A.BinOp DO RETURN HasCallE(e.left) OR HasCallE(e.right)
		| e: A.UnOp DO RETURN HasCallE(e.operand)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				IF HasCallE(e.elements.Get(i)(A.SetElem).first) OR HasCallE(e.elements.Get(i)(A.SetElem).last) THEN RETURN TRUE END
			END;
			RETURN FALSE
		ELSE RETURN FALSE
		END
	END HasCallE;

	PROCEDURE^ RngFacts (e: A.Expr; seen: A.Names; out: A.List; line, col: INTEGER);

	PROCEDURE RngFact1 (e: A.Expr; seen: A.Names; out: A.List; line, col: INTEGER);
	(* допущение для самого обозначения e, если его объявленный тип с диапазоном (не локальная и не параметр) *)
		VAR k, kind: INTEGER; b: ObvStr.Builder; t: Str;
	BEGIN
		IF e IS A.Ident THEN IF (RngVar(e(A.Ident).name, kind) = NIL) OR (kind # 4) THEN RETURN END END;
		k := RngIdx(RngType(e));
		IF (k >= 0) & ~HasCallE(e) THEN
			b := ObvStr.NewBuilder(); Text(e, b); t := b.Done();
			IF seen.Index(t^) < 0 THEN seen.Add(t); RngAssert(e, k, TRUE, out, line, col) END
		END
	END RngFact1;

	PROCEDURE RngFacts (e: A.Expr; seen: A.Names; out: A.List; line, col: INTEGER);
	(* допущения диапазона для всех чтений в e *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.Ident DO RngFact1(e, seen, out, line, col)
		| e: A.Field DO RngFacts(e.base, seen, out, line, col); RngFact1(e, seen, out, line, col)
		| e: A.Index DO RngFacts(e.base, seen, out, line, col); RngFacts(e.index, seen, out, line, col); RngFact1(e, seen, out, line, col)
		| e: A.Deref DO RngFacts(e.base, seen, out, line, col)
		| e: A.TypeGuard DO RngFacts(e.base, seen, out, line, col)
		| e: A.CallExpr DO
			IF e.callee IS A.Field THEN RngFacts(e.callee(A.Field).base, seen, out, line, col) END;
			FOR i := 0 TO e.args.len - 1 DO RngFacts(e.args.Get(i)(A.Expr), seen, out, line, col) END
		| e: A.BinOp DO RngFacts(e.left, seen, out, line, col); RngFacts(e.right, seen, out, line, col)
		| e: A.UnOp DO RngFacts(e.operand, seen, out, line, col)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				RngFacts(e.elements.Get(i)(A.SetElem).first, seen, out, line, col); RngFacts(e.elements.Get(i)(A.SetElem).last, seen, out, line, col)
			END
		ELSE
		END
	END RngFacts;

	PROCEDURE RngTargetFacts (e: A.Expr; seen: A.Names; out: A.List; line, col: INTEGER);
	(* чтения в обозначении цели присваивания (без самой цели) *)
	BEGIN
		WITH e: A.Field DO RngFacts(e.base, seen, out, line, col)
		| e: A.Index DO RngFacts(e.base, seen, out, line, col); RngFacts(e.index, seen, out, line, col)
		| e: A.Deref DO RngFacts(e.base, seen, out, line, col)
		| e: A.TypeGuard DO RngFacts(e.base, seen, out, line, col)
		ELSE
		END
	END RngTargetFacts;

	PROCEDURE RngProc (callee: A.Expr): A.ProcDecl;
	(* процедура модуля (или вложенная видимая), вызываемая по имени; NIL — иная *)
		VAR i, j: INTEGER; pr: A.ProcDecl;
	BEGIN
		IF ~(callee IS A.Ident) THEN RETURN NIL END;
		FOR i := 0 TO rngScopes.len - 1 DO
			pr := rngScopes.Get(i)(A.ProcDecl);
			IF pr.nested # NIL THEN
				FOR j := 0 TO pr.nested.len - 1 DO
					IF pr.nested.Get(j)(A.ProcDecl).name^ = callee(A.Ident).name^ THEN RETURN pr.nested.Get(j)(A.ProcDecl) END
				END
			END
		END;
		FOR j := 0 TO rngMod.procs.len - 1 DO
			IF rngMod.procs.Get(j)(A.ProcDecl).name^ = callee(A.Ident).name^ THEN RETURN rngMod.procs.Get(j)(A.ProcDecl) END
		END;
		RETURN NIL
	END RngProc;

	PROCEDURE RngBuiltin (callee: A.Expr): BOOLEAN;
	(* стандартная процедура/функция: имя без точки, не процедура и не переменная *)
		VAR k: INTEGER;
	BEGIN
		RETURN (callee IS A.Ident) & ~HasDot(callee(A.Ident).name) & (RngProc(callee) = NIL) & (RngVar(callee(A.Ident).name, k) = NIL)
	END RngBuiltin;

	PROCEDURE RngCall (callee: A.Expr; args: A.List; pre, out: A.List; line, col: INTEGER);
	(* после вызова: аргумент с диапазоном, переданный как VAR формальному другого типа (или неизвестной процедуре:
		импортной, методу, процедурной переменной), — проверка; INC/DEC — запись. Вызов через переменную/поле
		процедурного типа модуля (13.11): значение для формального T — проверка до вызова (в pre); VAR-аргумент того же
		диапазонного типа — допущение после вызова (каждая процедура этого типа имеет те же формальные T и обязана
		вернуть значение в диапазоне), другого типа — проверка *)
		VAR i, k, k2: INTEGER; pd: A.ProcDecl; fp: A.Param; a: A.Expr; pt: A.TypeExpr;
	BEGIN
		IF RngBuiltin(callee) THEN
			IF ((callee(A.Ident).name^ = "INC") OR (callee(A.Ident).name^ = "DEC")) & (args.len >= 1) THEN
				a := Arg(args, 0); k := RngIdx(RngType(a)); IF k >= 0 THEN RngAssert(a, k, FALSE, out, line, col) END
			END;
			RETURN
		END;
		pd := RngProc(callee); pt := NIL;
		IF pd = NIL THEN pt := RngRes(RngType(callee)); IF (pt # NIL) & ~(pt IS A.ProcType) THEN pt := NIL END END;
		FOR i := 0 TO args.len - 1 DO
			a := Arg(args, i); k := RngIdx(RngType(a));
			IF (pt # NIL) & (i < pt(A.ProcType).params.len) & (pt(A.ProcType).params.Get(i) IS A.Param) THEN
				fp := pt(A.ProcType).params.Get(i)(A.Param); k2 := RngIdx(fp.type);
				IF fp.byVar & ~fp.inMode THEN
					IF k >= 0 THEN RngAssert(a, k, k2 = k, out, line, col) END
				ELSIF k2 >= 0 THEN RngAssert(a, k2, FALSE, pre, line, col)
				END
			ELSIF k >= 0 THEN
				IF (pd # NIL) & (i < pd.params.len) THEN
					fp := pd.params.Get(i)(A.Param);
					IF fp.byVar & ~fp.inMode & (RngIdx(fp.type) # k) THEN RngAssert(a, k, FALSE, out, line, col) END
				ELSIF pd = NIL THEN RngAssert(a, k, FALSE, out, line, col)
				END
			END
		END
	END RngCall;

	PROCEDURE RngCalls (e: A.Expr; pre, out: A.List; line, col: INTEGER);
	(* вызовы функций в выражении e: проверки значений до оператора (pre) и VAR-аргументов после него (out) *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.CallExpr DO
			IF e.callee IS A.Field THEN RngCalls(e.callee(A.Field).base, pre, out, line, col) END;
			FOR i := 0 TO e.args.len - 1 DO RngCalls(e.args.Get(i)(A.Expr), pre, out, line, col) END;
			RngCall(e.callee, e.args, pre, out, line, col)
		| e: A.Field DO RngCalls(e.base, pre, out, line, col)
		| e: A.Index DO RngCalls(e.base, pre, out, line, col); RngCalls(e.index, pre, out, line, col)
		| e: A.Deref DO RngCalls(e.base, pre, out, line, col)
		| e: A.TypeGuard DO RngCalls(e.base, pre, out, line, col)
		| e: A.BinOp DO RngCalls(e.left, pre, out, line, col); RngCalls(e.right, pre, out, line, col)
		| e: A.UnOp DO RngCalls(e.operand, pre, out, line, col)
		ELSE
		END
	END RngCalls;

	PROCEDURE^ RngAssigned (l: A.List; names: A.Names);

	PROCEDURE RngAssignedE (e: A.Expr; names: A.Names);
	(* имена, которые могут измениться вызовами в e (аргументы-имена не стандартных процедур) *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO
				IF ~RngBuiltin(e.callee) & (e.args.Get(i) IS A.Ident) & (names.Index(e.args.Get(i)(A.Ident).name^) < 0) THEN
					names.Add(e.args.Get(i)(A.Ident).name)
				END;
				RngAssignedE(e.args.Get(i)(A.Expr), names)
			END
		| e: A.BinOp DO RngAssignedE(e.left, names); RngAssignedE(e.right, names)
		| e: A.UnOp DO RngAssignedE(e.operand, names)
		| e: A.Index DO RngAssignedE(e.base, names); RngAssignedE(e.index, names)
		| e: A.Field DO RngAssignedE(e.base, names)
		ELSE
		END
	END RngAssignedE;

	PROCEDURE RngAssigned (l: A.List; names: A.Names);
	(* имена, которым в l что-то присваивается (присваивание, INC/DEC, FOR, аргумент вызова) *)
		VAR i, j: INTEGER; s: ANYPTR; ce: A.CallExpr;
	BEGIN
		FOR i := 0 TO l.len - 1 DO
			s := l.Get(i);
			WITH s: A.Assign DO
				IF (s.target IS A.Ident) & (names.Index(s.target(A.Ident).name^) < 0) THEN names.Add(s.target(A.Ident).name) END;
				RngAssignedE(s.value, names)
			| s: A.CallStmt DO
				NEW(ce); ce.callee := s.callee; ce.args := s.args;
				IF (s.callee IS A.Ident) & ((s.callee(A.Ident).name^ = "INC") OR (s.callee(A.Ident).name^ = "DEC")) & (s.args.len >= 1)
					& (s.args.Get(0) IS A.Ident) & (names.Index(s.args.Get(0)(A.Ident).name^) < 0) THEN
					names.Add(s.args.Get(0)(A.Ident).name)
				END;
				RngAssignedE(ce, names)
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO RngAssignedE(s.branches.Get(j)(A.IfBranch).cond, names); RngAssigned(s.branches.Get(j)(A.IfBranch).body, names) END;
				RngAssigned(s.elseBody, names)
			| s: A.While DO RngAssignedE(s.cond, names); RngAssigned(s.body, names)
			| s: A.Repeat DO RngAssignedE(s.cond, names); RngAssigned(s.body, names)
			| s: A.For DO IF names.Index(s.var.name^) < 0 THEN names.Add(s.var.name) END; RngAssigned(s.body, names)
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO RngAssigned(s.branches.Get(j)(A.CaseBranch).body, names) END;
				RngAssigned(s.elseBody, names)
			| s: A.Loop DO RngAssigned(s.body, names)
			| s: A.With DO
				FOR j := 0 TO s.branches.len - 1 DO RngAssigned(s.branches.Get(j)(A.WithBranch).body, names) END;
				RngAssigned(s.elseBody, names)
			| s: A.Return DO RngAssignedE(s.value, names)
			ELSE
			END
		END
	END RngAssigned;

	PROCEDURE RngLoopInv (body: A.List; forVar: Str; VAR la: A.LoopAnnotation; line, col: INTEGER);
	(* неявный инвариант: имена с диапазоном, которые меняет цикл (параметры, глобальные; локальные — если им уже
		было присваивание раньше по тексту) *)
		VAR names: A.Names; i, k, kind: INTEGER; t: A.TypeExpr; n: Str;
	BEGIN
		names := A.NewNames(); RngAssigned(body, names);
		FOR i := 0 TO names.len - 1 DO
			n := names.Get(i); t := RngVar(n, kind); k := RngIdx(t);
			IF (k >= 0) & ((forVar = NIL) OR (n^ # forVar^)) & ((kind = 2) OR (kind = 4) OR (kind = 1) & (rngDef.Index(n^) >= 0)) THEN
				IF la = NIL THEN NEW(la); la.invariants := A.NewList(); la.variant := NIL; la.pureNoVariant := FALSE END;
				la.invariants.Add(RngCond(A.NewIdent(n, line, col), k))
			END
		END
	END RngLoopInv;

	PROCEDURE^ RngList (l: A.List; top: BOOLEAN): A.List;

	PROCEDURE RngStmt (s: ANYPTR; out: A.List; leading: BOOLEAN);
		VAR seen: A.Names; post, l, scratch: A.List; i, k: INTEGER; br: A.IfBranch; line, col: INTEGER; ce: A.CallExpr; tn: Str;
	BEGIN
		seen := A.NewNames(); post := A.NewList(); scratch := A.NewList(); line := s(A.Node).line; col := s(A.Node).col;
		WITH s: A.Assign DO
			RngFacts(s.value, seen, out, line, col); RngTargetFacts(s.target, seen, out, line, col);
			RngCalls(s.value, out, post, line, col);
			k := RngIdx(RngType(s.target)); IF k >= 0 THEN RngAssert(s.target, k, FALSE, post, line, col) END;
			out.Add(s); out.AddAll(post)
		| s: A.CallStmt DO
			IF s.callee IS A.Field THEN RngFacts(s.callee(A.Field).base, seen, out, line, col) END;
			FOR i := 0 TO s.args.len - 1 DO RngFacts(Arg(s.args, i), seen, out, line, col); RngCalls(Arg(s.args, i), out, post, line, col) END;
			RngCall(s.callee, s.args, out, post, line, col);
			out.Add(s); out.AddAll(post)
		| s: A.Return DO RngFacts(s.value, seen, out, line, col); out.Add(s)
		| s: A.If DO
			(* VAR-аргументы функций в условиях (13.11): проверки после вычисления условия — в начале ветви (условия
				0..i вычислены) и в начале ELSE (все) *)
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch); RngFacts(br.cond, seen, out, line, col); IF i = 0 THEN RngCalls(br.cond, out, scratch, line, col) END;
				l := A.NewList(); FOR k := 0 TO i DO RngCalls(s.branches.Get(k)(A.IfBranch).cond, scratch, l, line, col) END;
				l.AddAll(RngList(br.body, FALSE)); br.body := l
			END;
			l := A.NewList(); FOR k := 0 TO s.branches.len - 1 DO RngCalls(s.branches.Get(k)(A.IfBranch).cond, scratch, l, line, col) END;
			l.AddAll(RngList(s.elseBody, FALSE)); s.elseBody := l; out.Add(s)
		| s: A.While DO
			RngFacts(s.cond, seen, out, line, col);
			RngLoopInv(s.body, NIL, s.loopAnnotation, line, col);
			RngCalls(s.cond, out, scratch, line, col); l := A.NewList(); RngCalls(s.cond, scratch, l, line, col); RngFacts(s.cond, A.NewNames(), l, line, col); l.AddAll(RngList(s.body, FALSE)); RngCalls(s.cond, l, scratch, line, col); s.body := l;
			RngCalls(s.cond, scratch, post, line, col); out.Add(s); out.AddAll(post)
		| s: A.Repeat DO
			RngLoopInv(s.body, NIL, s.loopAnnotation, line, col);
			s.body := RngList(s.body, FALSE); RngCalls(s.cond, s.body, scratch, line, col); RngFacts(s.cond, A.NewNames(), s.body, line, col);
			RngCalls(s.cond, scratch, post, line, col);
			out.Add(s); out.AddAll(post)
		| s: A.For DO
			RngFacts(s.start, seen, out, line, col); RngFacts(s.end, seen, out, line, col);
			RngLoopInv(s.body, s.var.name, s.loopAnnotation, line, col);
			l := A.NewList(); k := RngIdx(RngType(s.var)); IF k >= 0 THEN RngAssert(s.var, k, FALSE, l, line, col) END;
			l.AddAll(RngList(s.body, FALSE)); s.body := l; out.Add(s)
		| s: A.Case DO
			RngFacts(s.expr, seen, out, line, col); RngCalls(s.expr, out, scratch, line, col);
			FOR i := 0 TO s.branches.len - 1 DO
				l := A.NewList(); RngCalls(s.expr, scratch, l, line, col); l.AddAll(RngList(s.branches.Get(i)(A.CaseBranch).body, FALSE));
				s.branches.Get(i)(A.CaseBranch).body := l
			END;
			l := A.NewList(); IF s.hasElse THEN RngCalls(s.expr, scratch, l, line, col) END;
			l.AddAll(RngList(s.elseBody, FALSE)); s.elseBody := l; out.Add(s)
		| s: A.Loop DO s.body := RngList(s.body, FALSE); out.Add(s)
		| s: A.With DO
			FOR i := 0 TO s.branches.len - 1 DO
				s.branches.Get(i)(A.WithBranch).body := RngList(s.branches.Get(i)(A.WithBranch).body, FALSE)
			END;
			s.elseBody := RngList(s.elseBody, FALSE); out.Add(s)
		| s: A.Assert DO
			IF s.ghost & (s.tag # NIL) & (ObvStr.Len(s.tag^) > 10) & (ObvStr.Sub(s.tag^, 0, 10)^ = "range in:.") THEN
				tn := ObvStr.Sub(s.tag^, 10, ObvStr.Len(s.tag^) - 10); k := rngT.Index(tn^);
				IF k < 0 THEN FailN("Formal.InRange: no Formal.Range for type ", tn, " in the module policy", line, col); RETURN END;
				RngFacts(s.cond, seen, out, line, col); RngAssert(s.cond, k, FALSE, out, line, col)
			ELSE
				IF ~s.ghost & ~leading THEN RngFacts(s.cond, seen, out, line, col) END;
				out.Add(s)
			END
		ELSE out.Add(s)
		END;
		l := A.NewList(); l.Add(s); RngAssigned(l, rngDef)
	END RngStmt;

	PROCEDURE RngList (l: A.List; top: BOOLEAN): A.List;
		VAR out: A.List; i: INTEGER; leading: BOOLEAN;
	BEGIN
		out := A.NewList(); leading := top;
		FOR i := 0 TO l.len - 1 DO
			IF err = NIL THEN
				IF ~(l.Get(i) IS A.Assert) THEN leading := FALSE END;
				RngStmt(l.Get(i), out, leading)
			END
		END;
		RETURN out
	END RngList;

	PROCEDURE RngClause (pr: A.ProcDecl; IN kw: ARRAY OF CHAR; e: A.Expr; carry: BOOLEAN);
		VAR an: A.Annotation; r: Carried; i: INTEGER; prm: A.Param;
	BEGIN
		an := ClauseText(kw, e); pr.annotations.Add(an);
		IF carry THEN
			r := Carry(pr.name, kw, pr.line); r.ann.Add(an); r.exprs.Add(e);
			FOR i := 0 TO pr.params.len - 1 DO
				prm := pr.params.Get(i)(A.Param); r.params.Add(prm.name);
				IF prm.byVar THEN r.modes.Add(ObvStr.New("VAR")) ELSIF prm.inMode THEN r.modes.Add(ObvStr.New("IN")) ELSE r.modes.Add(ObvStr.New("")) END
			END
		END
	END RngClause;

	PROCEDURE RngProcDecl (pr: A.ProcDecl; top: BOOLEAN);
	(* контракты параметров и результата с диапазоном, затем тело *)
		VAR i, k: INTEGER; prm: A.Param; res: A.ResultExpr; saved: A.List;
	BEGIN
		saved := rngScopes; rngScopes := A.NewList(); rngScopes.Add(pr); rngScopes.AddAll(saved);
		FOR i := 0 TO pr.params.len - 1 DO
			prm := pr.params.Get(i)(A.Param); k := RngIdx(prm.type);
			IF k >= 0 THEN
				RngClause(pr, "requires", RngCond(A.NewIdent(prm.name, prm.line, prm.col), k), top);
				IF prm.byVar & ~prm.inMode THEN RngClause(pr, "ensures", RngCond(A.NewIdent(prm.name, prm.line, prm.col), k), top) END
			END
		END;
		k := RngIdx(pr.returnType);
		IF k >= 0 THEN NEW(res); A.SetPos(res, pr.line, pr.col); RngClause(pr, "ensures", RngCond(res, k), top) END;
		IF pr.nested # NIL THEN FOR i := 0 TO pr.nested.len - 1 DO IF err = NIL THEN RngProcDecl(pr.nested.Get(i)(A.ProcDecl), FALSE) END END END;
		IF ~pr.dynSpec & ~pr.headingOnly & ~pr.isCode & (pr.body # NIL) & (err = NIL) THEN
			rngDef := A.NewNames(); pr.body := RngList(pr.body, TRUE)
		END;
		rngScopes := saved
	END RngProcDecl;

	(* начальные значения (13.11): глобальные, память NEW и их элементы/поля обнулены (CP/BlackBox), локальные — нет.
		Чтение глобальной, поля, элемента диапазонного типа даёт допущение range-fact, поэтому:
		- память, которая обнуляется (глобальная, поле записи, элемент массива), допустима для T, только если 0 в [lo, hi];
		- локальная переменная структурного типа с диапазонной компонентой не инициализирована — запрещена;
		скалярная локальная T допустима (её чтение допущения не получает), параметры и результаты — тоже. *)

	PROCEDURE RngNoZero (t: A.TypeExpr; OUT k: INTEGER): BOOLEAN;
	BEGIN
		k := RngIdx(t); RETURN (k >= 0) & ((rngLo[k] > 0) OR (rngHi[k] < 0))
	END RngNoZero;

	PROCEDURE RngHas (t: A.TypeExpr; depth: INTEGER): BOOLEAN;
	(* в значении типа t (без перехода по указателям) есть компонента диапазонного типа *)
		VAR i: INTEGER; nt: A.NamedType;
	BEGIN
		IF (t = NIL) OR (depth > 16) THEN RETURN FALSE END;
		IF RngIdx(t) >= 0 THEN RETURN TRUE END;
		t := RngRes(t);
		IF (t IS A.NamedType) & (rngS.Index(t(A.NamedType).name^) >= 0) THEN RETURN TRUE END;
		IF t IS A.ArrayType THEN RETURN RngHas(t(A.ArrayType).elem, depth + 1)
		ELSIF t IS A.RecordType THEN
			FOR i := 0 TO t(A.RecordType).fields.len - 1 DO
				IF RngHas(t(A.RecordType).fields.Get(i)(A.FieldDecl).type, depth + 1) THEN RETURN TRUE END
			END;
			IF t(A.RecordType).base # NIL THEN NEW(nt); nt.name := t(A.RecordType).base; RETURN RngHas(nt, depth + 1) END
		END;
		RETURN FALSE
	END RngHas;

	PROCEDURE RngNZ (t: A.TypeExpr; depth: INTEGER): BOOLEAN;
	(* в значении типа t (без перехода по указателям) есть компонента диапазонного типа без 0 *)
		VAR i, k: INTEGER; nt: A.NamedType;
	BEGIN
		IF (t = NIL) OR (depth > 16) THEN RETURN FALSE END;
		IF RngNoZero(t, k) THEN RETURN TRUE END;
		t := RngRes(t);
		IF t IS A.NamedType THEN k := rngS.Index(t(A.NamedType).name^); RETURN (k >= 0) & (rngSNZ.Get(k)^ = "1") END;
		IF t IS A.ArrayType THEN RETURN RngNZ(t(A.ArrayType).elem, depth + 1)
		ELSIF t IS A.RecordType THEN
			FOR i := 0 TO t(A.RecordType).fields.len - 1 DO
				IF RngNZ(t(A.RecordType).fields.Get(i)(A.FieldDecl).type, depth + 1) THEN RETURN TRUE END
			END;
			IF t(A.RecordType).base # NIL THEN NEW(nt); nt.name := t(A.RecordType).base; RETURN RngNZ(nt, depth + 1) END
		END;
		RETURN FALSE
	END RngNZ;

	PROCEDURE RngStore (t: A.TypeExpr; top: BOOLEAN; IN what: ARRAY OF CHAR; n: Str; line, col: INTEGER);
	(* t на месте обнуляемой памяти (top = FALSE) или на месте синонима/указателя (top = TRUE) *)
		VAR i, k: INTEGER; b: ObvStr.Builder;
	BEGIN
		IF (t = NIL) OR (err # NIL) THEN RETURN END;
		IF ~top & RngNoZero(t, k) THEN
			b := ObvStr.NewBuilder(); b.Add("Formal.Range: type "); b.AddStr(rngT.Get(k)); b.Add(" [");
			b.Int(rngLo[k]); b.Add(", "); b.Int(rngHi[k]); b.Add("] excludes 0, but "); b.Add(what); b.Add(" ");
			b.AddStr(n); b.Add(" is zero-initialized storage of it (allowed only for parameters, results and scalar locals)");
			Fail(b.Done()^, line, col); RETURN
		END;
		IF ~top & (RngRes(t) IS A.NamedType) & RngNZ(t, 0) THEN	(* импортный структурный тип (range-struct ... nozero) *)
			b := ObvStr.NewBuilder(); b.Add("Formal.Range: imported type "); b.AddStr(RngRes(t)(A.NamedType).name);
			b.Add(" has a component of a ranged type that excludes 0, but "); b.Add(what); b.Add(" ");
			b.AddStr(n); b.Add(" is zero-initialized storage of it (allowed only for parameters, results and scalar locals)");
			Fail(b.Done()^, line, col); RETURN
		END;
		WITH t: A.ArrayType DO RngStore(t.elem, FALSE, "an element of", n, line, col)
		| t: A.RecordType DO
			FOR i := 0 TO t.fields.len - 1 DO
				RngStore(t.fields.Get(i)(A.FieldDecl).type, FALSE, "field", t.fields.Get(i)(A.FieldDecl).name, line, col)
			END
		| t: A.PointerType DO RngStore(t.target, TRUE, what, n, line, col)
		ELSE
		END
	END RngStore;

	PROCEDURE RngLocals (pr: A.ProcDecl);
		VAR i: INTEGER; v: A.VarDecl;
	BEGIN
		FOR i := 0 TO pr.vars.len - 1 DO
			v := pr.vars.Get(i)(A.VarDecl);
			IF err = NIL THEN RngStore(v.type, TRUE, "local", v.name, v.line, v.col) END;
			IF (err = NIL) & ~(RngRes(v.type) IS A.PointerType) & (RngIdx(v.type) < 0) & RngHas(v.type, 0) THEN
				FailN("Formal.Range: local ", v.name, " is a structured variable with a component of a ranged type; locals are not initialized (declare it global or allocate it with NEW)", v.line, v.col)
			END
		END;
		IF pr.nested # NIL THEN FOR i := 0 TO pr.nested.len - 1 DO RngLocals(pr.nested.Get(i)(A.ProcDecl)) END END
	END RngLocals;

	PROCEDURE RngStorage (m: A.Module);
		VAR i: INTEGER; td: A.TypeDecl; v: A.VarDecl;
	BEGIN
		FOR i := 0 TO m.types.len - 1 DO td := m.types.Get(i)(A.TypeDecl); RngStore(td.type, TRUE, "type", td.name, td.line, td.col) END;
		FOR i := 0 TO m.vars.len - 1 DO v := m.vars.Get(i)(A.VarDecl); RngStore(v.type, FALSE, "global", v.name, v.line, v.col) END;
		FOR i := 0 TO m.procs.len - 1 DO IF err = NIL THEN RngLocals(m.procs.Get(i)(A.ProcDecl)) END END
	END RngStorage;

	PROCEDURE RngCarryField (td: A.TypeDecl; IN sep: ARRAY OF CHAR; f: Str; ft: A.TypeExpr);
	(* (*@ range-field: T.f D *) / (*@ range-field: T[] D *): компонента типа td с диапазонным типом D этого модуля *)
		VAR k: INTEGER; s: ObvStr.Builder; r: Carried;
	BEGIN
		k := RngIdx(ft);
		IF (k < 0) OR HasDot(rngT.Get(k)) THEN RETURN END;	(* диапазон чужого модуля: клиент его под этим именем не знает *)
		s := ObvStr.NewBuilder(); s.AddStr(td.name); s.Add(sep); IF f # NIL THEN s.AddStr(f) END; s.Char(" "); s.AddStr(rngT.Get(k));
		r := Carry(ObvStr.New(""), "range-field", td.line);
		r.ann.Add(A.NewAnnotation(s.Done(), td.line, td.col))
	END RngCarryField;

	PROCEDURE RngFieldsOf (td: A.TypeDecl);
	(* для ObvStubGen: экспортные поля диапазонного типа записи td (или записи за указателем td, с базами модуля) и
		элементы одномерного массива td — клиент получает факт при чтении и проверку при записи (раздел 16) *)
		VAR t: A.TypeExpr; i, guard: INTEGER; f: A.FieldDecl; nt: A.NamedType;
	BEGIN
		IF RngIdx(td.type) >= 0 THEN RETURN END;
		t := RngRes(td.type); IF (t # NIL) & (t IS A.PointerType) THEN t := RngRes(t(A.PointerType).target) END;
		IF (t # NIL) & (t IS A.ArrayType) & (t(A.ArrayType).lengths.len = 1) THEN RngCarryField(td, "[]", NIL, t(A.ArrayType).elem); RETURN END;
		guard := 0;
		WHILE (t # NIL) & (t IS A.RecordType) & (guard < 16) DO
			FOR i := 0 TO t(A.RecordType).fields.len - 1 DO
				f := t(A.RecordType).fields.Get(i)(A.FieldDecl);
				IF f.exported THEN RngCarryField(td, ".", f.name, f.type) END
			END;
			IF t(A.RecordType).base = NIL THEN t := NIL ELSE NEW(nt); nt.name := t(A.RecordType).base; t := RngRes(nt) END;
			IF (t # NIL) & (t IS A.PointerType) THEN t := RngRes(t(A.PointerType).target) END;
			INC(guard)
		END
	END RngFieldsOf;

	PROCEDURE RngStructs (m: A.Module);
	(* для ObvStubGen: экспортные структурные типы (не указатели, не синонимы диапазонного) с диапазонной компонентой —
		(*@ range-struct: R *) (nozero — компонента без 0): клиент применяет к ним правило начальных значений *)
		VAR i: INTEGER; td: A.TypeDecl; r: Carried; s: ObvStr.Builder;
	BEGIN
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl);
			IF td.exported & (RngIdx(td.type) < 0) & ~(RngRes(td.type) IS A.PointerType) & RngHas(td.type, 0) THEN
				s := ObvStr.NewBuilder(); s.AddStr(td.name); IF RngNZ(td.type, 0) THEN s.Add(" nozero") END;
				r := Carry(ObvStr.New(""), "range-struct", td.line);
				r.ann.Add(A.NewAnnotation(s.Done(), td.line, td.col))
			END;
			IF td.exported THEN RngFieldsOf(td) END
		END
	END RngStructs;

	PROCEDURE Ranges (m: A.Module);
		VAR i: INTEGER;
	BEGIN
		rngMod := m; rngScopes := A.NewList();
		RngStorage(m); IF err # NIL THEN RETURN END;
		RngStructs(m);
		FOR i := 0 TO m.procs.len - 1 DO IF err = NIL THEN RngProcDecl(m.procs.Get(i)(A.ProcDecl), TRUE) END END
	END Ranges;

	PROCEDURE ConstVal (m: A.Module; e: A.Expr; OUT v: LONGINT; depth: INTEGER): BOOLEAN;
	(* значение константного выражения: литералы, -, +, *, DIV, MOD, константы модуля *)
		VAR a, b: LONGINT; i: INTEGER;
	BEGIN
		v := 0; IF (e = NIL) OR (depth > 16) THEN RETURN FALSE END;
		WITH e: A.IntLit DO v := e.value; RETURN TRUE
		| e: A.CharLit DO v := e.value; RETURN TRUE
		| e: A.UnOp DO
			IF (e.op^ = "-") & ConstVal(m, e.operand, a, depth + 1) THEN v := -a; RETURN TRUE END;
			IF (e.op^ = "+") & ConstVal(m, e.operand, a, depth + 1) THEN v := a; RETURN TRUE END;
			RETURN FALSE
		| e: A.BinOp DO
			IF ~ConstVal(m, e.left, a, depth + 1) OR ~ConstVal(m, e.right, b, depth + 1) THEN RETURN FALSE END;
			IF e.op^ = "+" THEN v := a + b ELSIF e.op^ = "-" THEN v := a - b ELSIF e.op^ = "*" THEN v := a * b
			ELSIF (e.op^ = "DIV") & (b > 0) THEN v := a DIV b ELSIF (e.op^ = "MOD") & (b > 0) THEN v := a MOD b
			ELSE RETURN FALSE
			END;
			RETURN TRUE
		| e: A.Ident DO
			FOR i := 0 TO m.consts.len - 1 DO
				IF m.consts.Get(i)(A.ConstDecl).name^ = e.name^ THEN RETURN ConstVal(m, m.consts.Get(i)(A.ConstDecl).expr, v, depth + 1) END
			END;
			RETURN FALSE
		ELSE RETURN FALSE
		END
	END ConstVal;

	PROCEDURE AddRange (t: Str; lo, hi: LONGINT): BOOLEAN;
	BEGIN
		IF rngT.len >= LEN(rngLo) THEN RETURN FALSE END;
		rngLo[rngT.len] := lo; rngHi[rngT.len] := hi; rngT.Add(t); RETURN TRUE
	END AddRange;

	PROCEDURE Visible (m: A.Module; e: A.Expr): BOOLEAN;
	(* выражение из литералов, операций и экспортированных переменных/констант модуля (хотя бы одной переменной) *)
		VAR hasVar: BOOLEAN;

		PROCEDURE Ok (e: A.Expr): BOOLEAN;
			VAR k: INTEGER;
		BEGIN
			IF e = NIL THEN RETURN FALSE END;
			WITH e: A.Ident DO
				FOR k := 0 TO m.vars.len - 1 DO
					IF m.vars.Get(k)(A.VarDecl).name^ = e.name^ THEN hasVar := TRUE; RETURN m.vars.Get(k)(A.VarDecl).exported END
				END;
				FOR k := 0 TO m.consts.len - 1 DO
					IF m.consts.Get(k)(A.ConstDecl).name^ = e.name^ THEN RETURN m.consts.Get(k)(A.ConstDecl).exported END
				END;
				RETURN FALSE
			| e: A.NilLit DO RETURN TRUE
			| e: A.BoolLit DO RETURN TRUE
			| e: A.IntLit DO RETURN TRUE
			| e: A.CharLit DO RETURN TRUE
			| e: A.BinOp DO RETURN Ok(e.left) & Ok(e.right)
			| e: A.UnOp DO RETURN Ok(e.operand)
			ELSE RETURN FALSE
			END
		END Ok;

	BEGIN
		hasVar := FALSE;
		RETURN Ok(e) & hasVar
	END Visible;

	PROCEDURE LayerInvariant* (m: A.Module; e: A.Expr; visible: A.List): Str;
	(** инвариант модуля из слоя аннотаций (.ann, formal-module.md, раздел 19) — те же правила, что F.ModuleInv:
		результат — имя экспортированной записываемой переменной (с меткой экспорта *, не -) в e (ошибка) или NIL; конъюнкты верхнего
		уровня, видимые клиентам, добавляются в visible (of A.Expr) *)
		VAR wr: A.Names; i: INTEGER;

		PROCEDURE Split (e: A.Expr);
		BEGIN
			IF (e IS A.BinOp) & (e(A.BinOp).op^ = "&") THEN Split(e(A.BinOp).left); Split(e(A.BinOp).right)
			ELSIF Visible(m, e) THEN visible.Add(e)
			END
		END Split;

	BEGIN
		wr := A.NewNames();
		FOR i := 0 TO m.vars.len - 1 DO
			IF m.vars.Get(i)(A.VarDecl).exported & m.vars.Get(i)(A.VarDecl).writable THEN wr.Add(m.vars.Get(i)(A.VarDecl).name) END
		END;
		IF UsesIn(e, wr) # NIL THEN RETURN UsesIn(e, wr) END;
		Split(e); RETURN NIL
	END LayerInvariant;

	PROCEDURE ExprText* (e: A.Expr): Str;
	(** текст выражения, как его пишет политика в аннотации *)
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); Text(e, b); RETURN b.Done()
	END ExprText;

	(* --- машины состояний (TASK.md 16, docs/discussion/state-machines.md) -------------------------------------
		16.1 typestate: Formal.States("M", "s1 s2 ...") — машина M, состояния — целые константы модуля (разные значения);
		Formal.Transition("M", "a | b -> c | d [: Msg1 | Msg2]; ...") — рёбра (16.2: вид сообщения). Процедура:
		Formal.In(e, "[M:] s1 s2") — requires e IN S; Formal.To(e, "[M:] s1 s2") — ensures e IN S и ensures Edge(old(e), e)
		(Edge — стоять на месте или ребро M); Formal.Msg/Send/Recv(e, "[M:] Msg") — requires old(e) — источник ребра Msg,
		ensures (old(e), e) — ребро Msg. Машина e: префикс "M:", иначе e = M(...) (функция абстракции с именем машины),
		иначе единственная машина модуля.
		16.3: Formal.SystemState("v1, v2") — переменные модуля, состояние системы; Formal.SystemInv(cond) — инвариант
		системы (как ModuleInv: верен после BEGIN, сохраняется каждой процедурой, только над SystemState); Formal.Step —
		метка экспортной процедуры-шага: экспортная процедура без неё не пишет SystemState (прямо или через процедуры модуля).
		16.4: Formal.Refines(Next(Formal.OldInt(a), ..., a, ...)) — каждая экспортная процедура выполняет разрешённый шаг
		абстрактной машины (ensures над функцией абстракции); Formal.RefinesInit(Init(a, ...)) — тело модуля даёт начальное
		состояние (призрачная проверка "machine: refines init" в конце тела). *)

	PROCEDURE Tok (s: Str; VAR i: INTEGER): Str;
	(* слово [A-Za-z0-9_], "->" или один знак; NIL — конец; пробелы и запятые пропускаются *)
		VAR b: ObvStr.Builder; ch: CHAR;
	BEGIN
		WHILE (s[i] = " ") OR (s[i] = 9X) OR (s[i] = ",") OR (s[i] = 0AX) OR (s[i] = 0DX) DO INC(i) END;
		IF s[i] = 0X THEN RETURN NIL END;
		b := ObvStr.NewBuilder(); ch := s[i];
		IF (CAP(ch) >= "A") & (CAP(ch) <= "Z") OR (ch >= "0") & (ch <= "9") OR (ch = "_") THEN
			WHILE (CAP(s[i]) >= "A") & (CAP(s[i]) <= "Z") OR (s[i] >= "0") & (s[i] <= "9") OR (s[i] = "_") DO b.Char(s[i]); INC(i) END
		ELSIF (ch = "-") & (s[i + 1] = ">") THEN b.Add("->"); INC(i, 2)
		ELSE b.Char(ch); INC(i)
		END;
		RETURN b.Done()
	END Tok;

	PROCEDURE IsWord (t: Str): BOOLEAN;
	BEGIN
		RETURN (t # NIL) & ((CAP(t[0]) >= "A") & (CAP(t[0]) <= "Z") OR (t[0] = "_"))
	END IsWord;

	PROCEDURE FindMachine (n: Str): Machine;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO machines.len - 1 DO IF machines.Get(i)(Machine).name^ = n^ THEN RETURN machines.Get(i)(Machine) END END;
		RETURN NIL
	END FindMachine;

	PROCEDURE ParseTransitions (mc: Machine; s: Str; line, col: INTEGER);
	(* "a | b -> c | d [: M1 | M2]; ...; -> s0 | s1" (без источника — начальные состояния) *)
		VAR i, j, k, q: INTEGER; t: Str; src, dst, lab: A.Names;

		PROCEDURE Alts (out: A.Names; states: BOOLEAN): BOOLEAN;
		BEGIN
			LOOP
				IF ~IsWord(t) THEN RETURN FALSE END;
				IF states & (mc.states.Index(t^) < 0) THEN FailN("Formal.Transition: no state ", t, " in the machine", line, col); RETURN FALSE END;
				out.Add(t); t := Tok(s, i);
				IF (t = NIL) OR (t^ # "|") THEN RETURN TRUE END;
				t := Tok(s, i)
			END
		END Alts;

	BEGIN
		i := 0; t := Tok(s, i);
		WHILE t # NIL DO
			src := A.NewNames(); dst := A.NewNames(); lab := A.NewNames();
			IF t^ = "->" THEN	(* начальные состояния *)
				t := Tok(s, i);
				IF ~Alts(dst, TRUE) THEN IF err = NIL THEN Fail('Formal.Transition: expected initial states after "->"', line, col) END; RETURN END;
				IF (t # NIL) & (t^ # ";") THEN Fail('Formal.Transition: expected ";" after initial states', line, col); RETURN END;
				FOR k := 0 TO dst.len - 1 DO IF mc.init.Index(dst.Get(k)^) < 0 THEN mc.init.Add(dst.Get(k)) END END
			ELSE
				IF ~Alts(src, TRUE) OR (t = NIL) OR (t^ # "->") THEN
					IF err = NIL THEN Fail('Formal.Transition: expected "a | b -> c | d [: Msg]; ..."', line, col) END; RETURN
				END;
				t := Tok(s, i);
				IF ~Alts(dst, TRUE) THEN IF err = NIL THEN Fail('Formal.Transition: expected a target state after "->"', line, col) END; RETURN END;
				IF (t # NIL) & (t^ = ":") THEN
					t := Tok(s, i);
					IF ~Alts(lab, FALSE) THEN Fail('Formal.Transition: expected a message name after ":"', line, col); RETURN END
				ELSE lab.Add(ObvStr.New(""))
				END;
				IF (t # NIL) & (t^ # ";") THEN Fail('Formal.Transition: expected ";" between transitions', line, col); RETURN END;
				FOR j := 0 TO src.len - 1 DO
					FOR k := 0 TO dst.len - 1 DO
						FOR q := 0 TO lab.len - 1 DO mc.from.Add(src.Get(j)); mc.to.Add(dst.Get(k)); mc.label.Add(lab.Get(q)) END
					END
				END
			END;
			IF t # NIL THEN t := Tok(s, i) END
		END
	END ParseTransitions;

	PROCEDURE NewMachine (n: Str; line, col: INTEGER): Machine;
		VAR mc: Machine;
	BEGIN
		NEW(mc); mc.name := n; mc.states := A.NewNames(); mc.from := A.NewNames(); mc.to := A.NewNames(); mc.label := A.NewNames();
		mc.init := A.NewNames(); mc.fields := A.NewNames(); mc.sides := A.NewNames(); mc.sends := A.NewNames(); mc.recvs := A.NewNames();
		mc.payK := A.NewNames(); mc.payT := A.NewNames();
		mc.line := line; mc.col := col; mc.imported := FALSE; mc.literal := FALSE;
		RETURN mc
	END NewMachine;

	PROCEDURE StateRef (mc: Machine; st: Str; line, col: INTEGER): A.Expr;
	(* своя машина — константа модуля; импортная — её значение *)
		VAR k: INTEGER; il: A.IntLit;
	BEGIN
		k := mc.states.Index(st^);
		IF (mc.imported OR mc.literal) & (k >= 0) THEN
			NEW(il); il.value := mc.vals[k]; A.SetPos(il, line, col);
			IF mc.vals[k] < 0 THEN il.value := -mc.vals[k]; RETURN A.NewUnOp(ObvStr.New("-"), il, line, col) END;
			RETURN il
		END;
		RETURN A.NewIdent(st, line, col)
	END StateRef;

	PROCEDURE Eq (a, b: A.Expr; line, col: INTEGER): A.Expr;
	BEGIN
		RETURN A.NewBinOp(ObvStr.New("="), a, b, line, col)
	END Eq;

	PROCEDURE Or (a, b: A.Expr; line, col: INTEGER): A.Expr;
	BEGIN
		IF a = NIL THEN RETURN b END;
		RETURN A.NewBinOp(ObvStr.New("OR"), a, b, line, col)
	END Or;

	PROCEDURE Member (mc: Machine; e: A.Expr; sts: A.Names; line, col: INTEGER): A.Expr;
	(* (e = s1) OR (e = s2) ...; пустое множество — FALSE *)
		VAR r: A.Expr; i: INTEGER;
	BEGIN
		r := NIL;
		FOR i := 0 TO sts.len - 1 DO r := Or(r, Eq(e, StateRef(mc, sts.Get(i), line, col), line, col), line, col) END;
		IF r = NIL THEN r := BoolL(FALSE, line, col) END;
		RETURN r
	END Member;

	PROCEDURE OldOf (e: A.Expr; line, col: INTEGER): A.Expr;
		VAR args: A.List;
	BEGIN
		args := A.NewList(); args.Add(e); RETURN NewCall(QName("OldInt")^, args, line, col)
	END OldOf;

	PROCEDURE EdgeExpr (mc: Machine; o, n: A.Expr; IN lab: ARRAY OF CHAR; stay: BOOLEAN; line, col: INTEGER): A.Expr;
	(* стоять на месте (stay) или ребро (с видом lab, "" — любое) из o в n *)
		VAR r: A.Expr; i: INTEGER;
	BEGIN
		r := NIL; IF stay THEN r := Eq(n, o, line, col) END;
		FOR i := 0 TO mc.from.len - 1 DO
			IF (lab = "") OR (mc.label.Get(i)^ = lab) THEN
				r := Or(r, A.NewBinOp(ObvStr.New("&"), Eq(o, StateRef(mc, mc.from.Get(i), line, col), line, col),
					Eq(n, StateRef(mc, mc.to.Get(i), line, col), line, col), line, col), line, col)
			END
		END;
		IF r = NIL THEN r := BoolL(FALSE, line, col) END;
		RETURN r
	END EdgeExpr;

	PROCEDURE CarryParams (pr: A.ProcDecl);
	(* параметры у записей для ObvStubGen, добавленных после Proc *)
		VAR i, k: INTEGER; r: Carried; prm: A.Param;
	BEGIN
		FOR i := 0 TO carried.len - 1 DO
			r := carried.Get(i)(Carried);
			IF (r.proc^ = pr.name^) & (r.params.len = 0) & (r.modes.len = 0) THEN
				FOR k := 0 TO pr.params.len - 1 DO
					prm := pr.params.Get(k)(A.Param); r.params.Add(prm.name);
					IF prm.byVar THEN r.modes.Add(ObvStr.New("VAR")) ELSIF prm.inMode THEN r.modes.Add(ObvStr.New("IN"))
					ELSE r.modes.Add(ObvStr.New(""))
					END
				END
			END
		END
	END CarryParams;

	PROCEDURE NewCtx (pr: A.ProcDecl): Ctx;
		VAR c: Ctx;
	BEGIN
		NEW(c); c.pr := pr; c.univ := A.NewNames(); c.ghosts := A.NewNames(); c.snapNames := A.NewNames();
		c.snapVals := A.NewList(); c.used := A.NewNames(); c.body := NIL;
		RETURN c
	END NewCtx;

	PROCEDURE ProtocolMachine (n, text: Str; line, col: INTEGER): Machine;
	(* 16.2: грамматика протокола над видами сообщений — последовательность "a ; b", выбор "a | b", повтор "a*", скобки —
		в автомат Глушкова: состояние s0 — начало, s1..sn — позиции видов в тексте; ребро s0 -> sp : вид p для p из first,
		sq -> sp : вид p для p из follow(q). Ошибка разбора — Fail, NIL *)
		CONST max = 64;
		TYPE Set = ARRAY max + 1 OF BOOLEAN;
			Gl = RECORD null: BOOLEAN; first, last: Set END;
		VAR i, np, p, q: INTEGER; labs, pk, pt: A.Names; follow: ARRAY max + 1 OF Set; g: Gl; mc: Machine; ok: BOOLEAN; b: ObvStr.Builder;

		PROCEDURE Word (): Str;
			VAR j: INTEGER;
		BEGIN
			j := i;
			WHILE (text[i] # 0X) & ((CAP(text[i]) >= "A") & (CAP(text[i]) <= "Z") OR (text[i] >= "0") & (text[i] <= "9") OR (text[i] = "_")) DO INC(i) END;
			IF i = j THEN RETURN NIL END;
			RETURN ObvStr.Sub(text^, j, i - j)
		END Word;

		PROCEDURE Skip;
		BEGIN
			WHILE (text[i] # 0X) & ObvStr.IsSpace(text[i]) DO INC(i) END
		END Skip;

		PROCEDURE Clear (VAR x: Set);
			VAR k: INTEGER;
		BEGIN
			FOR k := 0 TO max DO x[k] := FALSE END
		END Clear;

		PROCEDURE Union (VAR x: Set; IN y: Set);
			VAR k: INTEGER;
		BEGIN
			FOR k := 0 TO max DO IF y[k] THEN x[k] := TRUE END END
		END Union;

		PROCEDURE Link (IN from, to: Set);	(* follow(q) += to для q из from *)
			VAR k: INTEGER;
		BEGIN
			FOR k := 0 TO max DO IF from[k] THEN Union(follow[k], to) END END
		END Link;

		PROCEDURE^ Choice (VAR r: Gl);

		PROCEDURE Atom (VAR r: Gl);
			VAR w, ty: Str;
		BEGIN
			Skip; r.null := FALSE; Clear(r.first); Clear(r.last);
			IF ~ok THEN RETURN END;
			IF text[i] = "(" THEN
				INC(i); Choice(r); Skip;
				IF text[i] # ")" THEN ok := FALSE; RETURN END;
				INC(i)
			ELSE
				w := Word(); IF (w = NIL) OR (np >= max) THEN ok := FALSE; RETURN END;
				Skip;
				IF text[i] = "(" THEN	(* вид с грузом: Req(Buf) *)
					INC(i); Skip; ty := Word(); Skip;
					IF (ty = NIL) OR (text[i] # ")") THEN ok := FALSE; RETURN END;
					INC(i);
					IF pk.Index(w^) < 0 THEN pk.Add(w); pt.Add(ty) ELSIF pt.Get(pk.Index(w^))^ # ty^ THEN ok := FALSE; RETURN END
				END;
				INC(np); labs.Add(w); r.first[np] := TRUE; r.last[np] := TRUE
			END
		END Atom;

		PROCEDURE Factor (VAR r: Gl);
		BEGIN
			Atom(r); Skip;
			WHILE ok & (text[i] = "*") DO INC(i); Link(r.last, r.first); r.null := TRUE; Skip END
		END Factor;

		PROCEDURE Seq (VAR r: Gl);
			VAR z: Gl;
		BEGIN
			Factor(r); Skip;
			WHILE ok & (text[i] = ";") DO
				INC(i); Factor(z); Skip;
				Link(r.last, z.first);
				IF r.null THEN Union(r.first, z.first) END;
				IF z.null THEN Union(z.last, r.last) END;
				r.last := z.last; r.null := r.null & z.null
			END
		END Seq;

		PROCEDURE Choice (VAR r: Gl);
			VAR z: Gl;
		BEGIN
			Seq(r); Skip;
			WHILE ok & (text[i] = "|") DO
				INC(i); Seq(z); Skip;
				Union(r.first, z.first); Union(r.last, z.last); r.null := r.null OR z.null
			END
		END Choice;

		PROCEDURE St (k: INTEGER): Str;
			VAR sb: ObvStr.Builder;
		BEGIN
			sb := ObvStr.NewBuilder(); sb.Char("s"); sb.Int(k); RETURN sb.Done()
		END St;

	BEGIN
		i := 0; np := 0; ok := TRUE; labs := A.NewNames(); labs.Add(ObvStr.New("")); pk := A.NewNames(); pt := A.NewNames();
		FOR p := 0 TO max DO Clear(follow[p]) END;
		Choice(g); Skip;
		IF ~ok OR (text[i] # 0X) OR (np = 0) THEN
			b := ObvStr.NewBuilder(); b.Add("Formal.Protocol: cannot read the protocol of "); b.AddStr(n);
			b.Add(' (message names, "a ; b", "a | b", "a*", parentheses, "Msg(T)" for a message carrying T; at most 64 messages)'); Fail(b.Done()^, line, col); RETURN NIL
		END;
		mc := NewMachine(n, line, col); mc.literal := TRUE; mc.payK := pk; mc.payT := pt;
		FOR p := 0 TO np DO mc.states.Add(St(p)); mc.vals[p] := p END;
		mc.init.Add(St(0));
		FOR p := 1 TO np DO IF g.first[p] THEN mc.from.Add(St(0)); mc.to.Add(St(p)); mc.label.Add(labs.Get(p)) END END;
		FOR q := 1 TO np DO
			FOR p := 1 TO np DO IF follow[q][p] THEN mc.from.Add(St(q)); mc.to.Add(St(p)); mc.label.Add(labs.Get(p)) END END
		END;
		RETURN mc
	END ProtocolMachine;

	PROCEDURE MachinePolicy (m: A.Module; callee: A.Expr; args: A.List; line, col: INTEGER);
		VAR mc: Machine; i, k: INTEGER; t, n: Str; v: LONGINT; found: BOOLEAN; vals: ARRAY 256 OF LONGINT; lg: LiveGoal;
	BEGIN
		IF IsF(callee, "States") OR IsF(callee, "Transition") THEN
			IF (args.len # 2) OR (StrOf(Arg(args, 0)) = NIL) OR (StrOf(Arg(args, 1)) = NIL) THEN
				Fail('Formal.States/Formal.Transition expect two strings: Formal.States("M", "s1 s2"), Formal.Transition("M", "s1 -> s2")', line, col); RETURN
			END;
			n := StrOf(Arg(args, 0)); mc := FindMachine(n);
			IF IsF(callee, "States") THEN
				IF mc # NIL THEN FailN("Formal.States: a second declaration of the machine ", n, "", line, col); RETURN END;
				mc := NewMachine(n, line, col);
				i := 0; t := Tok(StrOf(Arg(args, 1)), i);
				WHILE t # NIL DO
					IF ~IsWord(t) THEN Fail('Formal.States: expected state names: Formal.States("M", "idle open closed")', line, col); RETURN END;
					IF mc.states.Index(t^) >= 0 THEN FailN("Formal.States: state ", t, " twice", line, col); RETURN END;
					IF ~ConstVal(m, A.NewIdent(t, line, col), v, 0) THEN FailN("Formal.States: state ", t, " is not an integer constant of this module", line, col); RETURN END;
					IF mc.states.len >= LEN(vals) THEN Fail("Formal.States: too many states", line, col); RETURN END;
					FOR k := 0 TO mc.states.len - 1 DO
						IF vals[k] = v THEN FailN("Formal.States: state ", t, " has the value of another state", line, col); RETURN END
					END;
					vals[mc.states.len] := v; mc.states.Add(t); t := Tok(StrOf(Arg(args, 1)), i)
				END;
				IF mc.states.len = 0 THEN FailN("Formal.States: no states in the machine ", n, "", line, col); RETURN END;
				FOR k := 0 TO mc.states.len - 1 DO mc.vals[k] := vals[k] END;
				machines.Add(mc)
			ELSE
				IF mc = NIL THEN FailN("Formal.Transition: no Formal.States for the machine ", n, " before it", line, col); RETURN END;
				ParseTransitions(mc, StrOf(Arg(args, 1)), line, col)
			END
		ELSIF IsF(callee, "StateField") THEN
			IF (args.len # 2) OR (StrOf(Arg(args, 0)) = NIL) OR (StrOf(Arg(args, 1)) = NIL) THEN
				Fail('Formal.StateField expects a machine and a field: Formal.StateField("M", "T.f")', line, col); RETURN
			END;
			mc := FindMachine(StrOf(Arg(args, 0)));
			IF mc = NIL THEN FailN("Formal.StateField: no Formal.States for the machine ", StrOf(Arg(args, 0)), " before it", line, col); RETURN END;
			mc.fields.Add(StrOf(Arg(args, 1)))
		ELSIF IsF(callee, "Eventually") OR IsF(callee, "LeadsTo") THEN
			IF IsF(callee, "Eventually") & (args.len # 1) THEN Fail("Formal.Eventually expects one expression", line, col); RETURN END;
			IF IsF(callee, "LeadsTo") & (args.len # 2) THEN Fail("Formal.LeadsTo expects two expressions: Formal.LeadsTo(p, q)", line, col); RETURN END;
			NEW(lg); lg.meas := A.NewList(); lg.fair := A.NewNames(); lg.wit := A.NewList(); lg.line := line; lg.col := col;
			IF args.len = 2 THEN lg.pre := Arg(args, 0); lg.goal := Arg(args, 1) ELSE lg.pre := NIL; lg.goal := Arg(args, 0) END;
			lives.Add(lg)
		ELSIF IsF(callee, "Progress") OR IsF(callee, "Fair") OR IsF(callee, "FairAt") THEN
			IF lives.len = 0 THEN Fail("Formal.Progress/Fair/FairAt: no goal before it (Formal.Eventually or Formal.LeadsTo)", line, col); RETURN END;
			lg := lives.Get(lives.len - 1)(LiveGoal);
			IF IsF(callee, "Progress") THEN
				IF args.len # 1 THEN Fail("Formal.Progress expects one expression", line, col); RETURN END;
				lg.meas.Add(Arg(args, 0))
			ELSIF IsF(callee, "Fair") THEN
				IF (args.len # 1) OR (StrOf(Arg(args, 0)) = NIL) THEN Fail('Formal.Fair expects step names: Formal.Fair("Step") or Formal.Fair("A, B")', line, col); RETURN END;
				i := 0; t := Tok(StrOf(Arg(args, 0)), i);
				IF t = NIL THEN Fail('Formal.Fair expects step names: Formal.Fair("Step") or Formal.Fair("A, B")', line, col); RETURN END;
				WHILE t # NIL DO
					IF lg.fair.Index(t^) >= 0 THEN FailN("Formal.Fair: the step ", t, " is fair twice for one goal", line, col); RETURN END;
					lg.fair.Add(t); lg.wit.Add(A.NewList()); t := Tok(StrOf(Arg(args, 0)), i)
				END
			ELSE
				IF (args.len # 2) OR (StrOf(Arg(args, 0)) = NIL) THEN Fail('Formal.FairAt expects a fair step and a witness: Formal.FairAt("Step", e)', line, col); RETURN END;
				k := lg.fair.Index(StrOf(Arg(args, 0))^);
				IF k < 0 THEN FailN("Formal.FairAt: ", StrOf(Arg(args, 0)), " is not a fair step of this goal (Formal.Fair before it)", line, col); RETURN END;
				lg.wit.Get(k)(A.List).Add(Arg(args, 1))
			END
		ELSIF IsF(callee, "Protocol") THEN
			IF (args.len # 2) OR (StrOf(Arg(args, 0)) = NIL) OR (StrOf(Arg(args, 1)) = NIL) THEN
				Fail('Formal.Protocol expects a machine and a protocol: Formal.Protocol("M", "(Req ; Retry* ; (Resp | Busy))*")', line, col); RETURN
			END;
			IF FindMachine(StrOf(Arg(args, 0))) # NIL THEN FailN("Formal.Protocol: a second declaration of the machine ", StrOf(Arg(args, 0)), "", line, col); RETURN END;
			mc := ProtocolMachine(StrOf(Arg(args, 0)), StrOf(Arg(args, 1)), line, col); IF mc = NIL THEN RETURN END;
			machines.Add(mc)
		ELSIF IsF(callee, "Tells") THEN
			IF (args.len # 2) OR (StrOf(Arg(args, 0)) = NIL) OR (StrOf(Arg(args, 1)) = NIL) THEN
				Fail('Formal.Tells expects a send procedure and a machine: Formal.Tells("Tell", "M")', line, col); RETURN
			END;
			IF FindMachine(StrOf(Arg(args, 1))) = NIL THEN FailN("Formal.Tells: no Formal.States for the machine ", StrOf(Arg(args, 1)), " before it", line, col); RETURN END;
			IF tellP.Index(StrOf(Arg(args, 0))^) >= 0 THEN FailN("Formal.Tells: a second machine for the send procedure ", StrOf(Arg(args, 0)), "", line, col); RETURN END;
			tellP.Add(StrOf(Arg(args, 0))); tellM.Add(StrOf(Arg(args, 1)))
		ELSIF IsF(callee, "SystemState") THEN
			IF (args.len # 1) OR (StrOf(Arg(args, 0)) = NIL) THEN Fail('Formal.SystemState expects a string: Formal.SystemState("v1, v2")', line, col); RETURN END;
			i := 0; t := Tok(StrOf(Arg(args, 0)), i);
			WHILE t # NIL DO
				found := FALSE;
				FOR k := 0 TO m.vars.len - 1 DO
					IF m.vars.Get(k)(A.VarDecl).name^ = t^ THEN
						found := TRUE;
						IF m.vars.Get(k)(A.VarDecl).exported & m.vars.Get(k)(A.VarDecl).writable THEN
							FailN("Formal.SystemState: ", t, " is exported writable (x*): only steps may change the system state; export it read-only (x-)", line, col); RETURN
						END
					END
				END;
				IF ~found THEN FailN("Formal.SystemState: ", t, " is not a variable of this module", line, col); RETURN END;
				IF sysVars.Index(t^) < 0 THEN sysVars.Add(t) END;
				t := Tok(StrOf(Arg(args, 0)), i)
			END
		ELSIF IsF(callee, "RefinesModule") THEN
			IF (args.len < 1) OR (args.len > 2) OR (StrOf(Arg(args, 0)) = NIL) OR (args.len = 2) & (StrOf(Arg(args, 1)) = NIL) THEN
				Fail('Formal.RefinesModule expects a module name and optionally the refining procedures: Formal.RefinesModule("Spec", "P1 P2")', line, col); RETURN
			END;
			IF refMod # NIL THEN Fail("Formal.RefinesModule: a second abstract machine in the module policy", line, col); RETURN END;
			refMod := StrOf(Arg(args, 0)); refModLine := line; refModCol := col;
			IF args.len = 2 THEN
				refProcs := A.NewNames(); i := 0; t := Tok(StrOf(Arg(args, 1)), i);
				WHILE t # NIL DO refProcs.Add(t); t := Tok(StrOf(Arg(args, 1)), i) END
			END
		ELSIF IsF(callee, "AbsHidden") THEN
			IF (args.len # 1) OR (StrOf(Arg(args, 0)) = NIL) THEN Fail('Formal.AbsHidden expects a list of variable names: Formal.AbsHidden("v w")', line, col); RETURN END;
			i := 0; t := Tok(StrOf(Arg(args, 0)), i);
			WHILE t # NIL DO absHid.Add(t); t := Tok(StrOf(Arg(args, 0)), i) END
		ELSIF IsF(callee, "AbsVar") THEN
			IF (args.len # 2) OR (StrOf(Arg(args, 0)) = NIL) THEN Fail('Formal.AbsVar expects a variable name and an expression: Formal.AbsVar("v", e)', line, col); RETURN END;
			IF absN.Index(StrOf(Arg(args, 0))^) >= 0 THEN FailN("Formal.AbsVar: a second abstraction of ", StrOf(Arg(args, 0)), "", line, col); RETURN END;
			absN.Add(StrOf(Arg(args, 0))); absE.Add(Arg(args, 1))
		ELSIF IsF(callee, "Refines") OR IsF(callee, "RefinesInit") THEN
			IF args.len # 1 THEN Fail("Formal.Refines/Formal.RefinesInit expect one boolean expression", line, col); RETURN END;
			IF IsF(callee, "Refines") THEN
				IF refines # NIL THEN Fail("Formal.Refines: a second refinement relation in the module policy", line, col); RETURN END;
				refines := Arg(args, 0); refLine := line; refCol := col
			ELSE
				IF refInit # NIL THEN Fail("Formal.RefinesInit: a second initial condition in the module policy", line, col); RETURN END;
				refInit := Arg(args, 0); initLine := line; initCol := col
			END
		END
	END MachinePolicy;

	PROCEDURE^ Writes (m: A.Module; l: A.List; writers: A.Names): BOOLEAN;

	PROCEDURE WritesS (m: A.Module; s: ANYPTR; writers: A.Names): BOOLEAN;
	(* оператор пишет переменную состояния системы: присваивание, INC/DEC/INCL/EXCL/NEW, VAR-аргумент — переменная
		состояния (грубо: любой аргумент-обозначение), вызов процедуры модуля из writers *)
		VAR r: A.Expr; j: INTEGER; n: Str;
	BEGIN
		WITH s: A.Assign DO
			r := Root(s.target); RETURN (r IS A.Ident) & (sysVars.Index(r(A.Ident).name^) >= 0)
		| s: A.CallStmt DO
			IF s.callee IS A.Ident THEN
				n := s.callee(A.Ident).name;
				IF writers.Index(n^) >= 0 THEN RETURN TRUE END;
				IF (n^ = "INC") OR (n^ = "DEC") OR (n^ = "INCL") OR (n^ = "EXCL") OR (n^ = "NEW") OR (n^ = "COPY") THEN
					FOR j := 0 TO s.args.len - 1 DO
						r := Root(s.args.Get(j)(A.Expr));
						IF (r IS A.Ident) & (sysVars.Index(r(A.Ident).name^) >= 0) & ((j = 0) OR (n^ = "COPY")) THEN RETURN TRUE END
					END
				END
			END;
			RETURN FALSE
		| s: A.If DO
			FOR j := 0 TO s.branches.len - 1 DO IF Writes(m, s.branches.Get(j)(A.IfBranch).body, writers) THEN RETURN TRUE END END;
			RETURN Writes(m, s.elseBody, writers)
		| s: A.While DO RETURN Writes(m, s.body, writers)
		| s: A.Repeat DO RETURN Writes(m, s.body, writers)
		| s: A.For DO RETURN Writes(m, s.body, writers)
		| s: A.Loop DO RETURN Writes(m, s.body, writers)
		| s: A.Case DO
			FOR j := 0 TO s.branches.len - 1 DO IF Writes(m, s.branches.Get(j)(A.CaseBranch).body, writers) THEN RETURN TRUE END END;
			RETURN Writes(m, s.elseBody, writers)
		| s: A.With DO
			FOR j := 0 TO s.branches.len - 1 DO IF Writes(m, s.branches.Get(j)(A.WithBranch).body, writers) THEN RETURN TRUE END END;
			RETURN Writes(m, s.elseBody, writers)
		ELSE RETURN FALSE
		END
	END WritesS;

	PROCEDURE Writes (m: A.Module; l: A.List; writers: A.Names): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO l.len - 1 DO IF WritesS(m, l.Get(i), writers) THEN RETURN TRUE END END;
		RETURN FALSE
	END Writes;

	PROCEDURE Has (IN s, sub: ARRAY OF CHAR): BOOLEAN;
		VAR i, j: INTEGER;
	BEGIN
		i := 0;
		WHILE s[i] # 0X DO
			j := 0; WHILE (sub[j] # 0X) & (s[i + j] = sub[j]) DO INC(j) END;
			IF sub[j] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN sub[0] = 0X
	END Has;

	PROCEDURE Cat3 (IN a, b, c: ARRAY OF CHAR): Str;
		VAR s: ObvStr.Builder;
	BEGIN
		s := ObvStr.NewBuilder(); s.Add(a); s.Add(b); s.Add(c); RETURN s.Done()
	END Cat3;

	(* --- отношение шага 16.3 (для заглушки — уточнение между модулями 16.4 — и bin/obv extract-tla) ------- *)

	PROCEDURE FoldConsts* (m: A.Module; e: A.Expr): A.Expr;
	(** копия e: целые константы модуля m — литералы *)
		VAR names: A.Names; vals: A.List; i: INTEGER; v: LONGINT; cd: A.ConstDecl;
	BEGIN
		names := A.NewNames(); vals := A.NewList();
		FOR i := 0 TO m.consts.len - 1 DO
			cd := m.consts.Get(i)(A.ConstDecl);
			IF ConstVal(m, cd.expr, v, 0) THEN
				names.Add(cd.name);
				IF v < 0 THEN vals.Add(A.NewUnOp(ObvStr.New("-"), IntL(-v, e.line, e.col), e.line, e.col)) ELSE vals.Add(IntL(v, e.line, e.col)) END
			END
		END;
		RETURN Subst(e, names, vals)
	END FoldConsts;

	PROCEDURE FindProc (m: A.Module; n: Str): A.ProcDecl;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO m.procs.len - 1 DO IF m.procs.Get(i)(A.ProcDecl).name^ = n^ THEN RETURN m.procs.Get(i)(A.ProcDecl) END END;
		RETURN NIL
	END FindProc;

	PROCEDURE ReqOf (pd: A.ProcDecl): A.Expr;
	(* конъюнкция requires процедуры pd (из блоков Formal); NIL — нет *)
		VAR i: INTEGER; r: Carried; g: A.Expr;
	BEGIN
		g := NIL;
		FOR i := 0 TO carried.len - 1 DO
			r := carried.Get(i)(Carried);
			IF (r.proc^ = pd.name^) & (r.kw^ = "requires") & (r.exprs.len > 0) THEN
				IF g = NIL THEN g := r.exprs.Get(0)(A.Expr) ELSE g := A.NewBinOp(ObvStr.New("&"), g, r.exprs.Get(0)(A.Expr), pd.line, pd.col) END
			END
		END;
		RETURN g
	END ReqOf;

	PROCEDURE Call3 (IN f: ARRAY OF CHAR; a, b, c: A.Expr): A.CallExpr;
		VAR ce: A.CallExpr;
	BEGIN
		NEW(ce); ce.callee := A.NewIdent(ObvStr.New(f), a.line, a.col); A.SetPos(ce, a.line, a.col);
		ce.args := A.NewList(); ce.args.Add(a); IF b # NIL THEN ce.args.Add(b) END; IF c # NIL THEN ce.args.Add(c) END;
		RETURN ce
	END Call3;

	PROCEDURE ArrLen* (m: A.Module; IN name: ARRAY OF CHAR): INTEGER;
	(** длина одномерного массива-переменной name модуля m (постоянная); -1 — не массив *)
		VAR i: INTEGER; vd: A.VarDecl; at: A.ArrayType; v: LONGINT;
	BEGIN
		FOR i := 0 TO m.vars.len - 1 DO
			vd := m.vars.Get(i)(A.VarDecl);
			IF (vd.name^ = name) & (vd.type IS A.ArrayType) THEN
				at := vd.type(A.ArrayType);
				IF (at.lengths.len = 1) & (at.lengths.Get(0) # NIL) & ConstVal(m, at.lengths.Get(0)(A.Expr), v, 0) THEN RETURN SHORT(v) END
			END
		END;
		RETURN -1
	END ArrLen;

	PROCEDURE ArrFull (m: A.Module; e: A.Expr; n: INTEGER): BOOLEAN;
	(* e — цепочка "$EXCEPT" над "$ARR", постоянные индексы покрывают 0..n-1, значения без переменных состояния *)
		VAR seen: POINTER TO ARRAY OF BOOLEAN; i: INTEGER; v: LONGINT; c: A.CallExpr;
	BEGIN
		NEW(seen, n);
		WHILE (e IS A.CallExpr) & (e(A.CallExpr).callee(A.Ident).name^ = "$EXCEPT") DO
			c := e(A.CallExpr);
			IF ~ConstVal(m, c.args.Get(1)(A.Expr), v, 0) OR (v < 0) OR (v >= n) THEN RETURN FALSE END;
			IF UsesIn(c.args.Get(2)(A.Expr), sysVars) # NIL THEN RETURN FALSE END;
			seen[SHORT(v)] := TRUE; e := c.args.Get(0)(A.Expr)
		END;
		IF ~((e IS A.CallExpr) & (e(A.CallExpr).callee(A.Ident).name^ = "$ARR")) THEN RETURN FALSE END;
		FOR i := 0 TO n - 1 DO IF ~seen[i] THEN RETURN FALSE END END;
		RETURN TRUE
	END ArrFull;

	PROCEDURE^ SymList (m: A.Module; l: A.List; vars: A.Names; env: A.List; guards: A.List; depth: INTEGER; VAR why: Str): BOOLEAN;

	PROCEDURE SymStmt (m: A.Module; x: ANYPTR; vars: A.Names; env: A.List; guards: A.List; depth: INTEGER; VAR why: Str): BOOLEAN;
	(* символьное выполнение оператора шага над vars (env — текущие значения); guards — охраны вызванных процедур *)
		VAR k, j, i: INTEGER; n: Str; d: A.Expr; pd: A.ProcDecl; e1, e2: A.List; g1, g2: A.List; c: A.Expr; br: A.IfBranch;
	BEGIN
		WITH x: A.Assign DO
			IF tlaArrays & (x.target IS A.Index) & (x.target(A.Index).base IS A.Ident) & (vars.Index(x.target(A.Index).base(A.Ident).name^) >= 0) THEN
				k := vars.Index(x.target(A.Index).base(A.Ident).name^);
				IF HasCallE(x.value) OR HasCallE(x.target(A.Index).index) THEN why := ObvStr.New("a call in an assigned value"); RETURN FALSE END;
				env.Set(k, Call3("$EXCEPT", env.Get(k)(A.Expr), Subst(x.target(A.Index).index, vars, env), Subst(x.value, vars, env)));
				RETURN TRUE
			END;
			IF ~(x.target IS A.Ident) OR (vars.Index(x.target(A.Ident).name^) < 0) THEN why := ObvStr.New("assignment to something other than a system state variable"); RETURN FALSE END;
			k := vars.Index(x.target(A.Ident).name^);
			IF HasCallE(x.value) THEN why := ObvStr.New("a call in an assigned value"); RETURN FALSE END;
			env.Set(k, Subst(x.value, vars, env)); RETURN TRUE
		| x: A.CallStmt DO
			IF ~(x.callee IS A.Ident) THEN why := ObvStr.New("a call of a method or a procedure value"); RETURN FALSE END;
			n := x.callee(A.Ident).name;
			IF ((n^ = "INC") OR (n^ = "DEC")) & (x.args.len >= 1) & (x.args.len <= 2) & (x.args.Get(0) IS A.Ident) THEN
				k := vars.Index(x.args.Get(0)(A.Ident).name^);
				IF k < 0 THEN why := ObvStr.New("INC/DEC of something other than a system state variable"); RETURN FALSE END;
				IF x.args.len = 2 THEN d := Subst(x.args.Get(1)(A.Expr), vars, env) ELSE d := IntL(1, x.line, x.col) END;
				IF n^ = "INC" THEN env.Set(k, A.NewBinOp(ObvStr.New("+"), env.Get(k)(A.Expr), d, x.line, x.col))
				ELSE env.Set(k, A.NewBinOp(ObvStr.New("-"), env.Get(k)(A.Expr), d, x.line, x.col))
				END;
				RETURN TRUE
			END;
			pd := FindProc(m, n);
			IF (pd = NIL) OR (x.args.len # 0) OR (pd.params.len # 0) OR (depth > 8) THEN why := Cat3("a call of ", n^, " (only parameterless procedures of the module)"); RETURN FALSE END;
			c := ReqOf(pd); IF c # NIL THEN guards.Add(Subst(c, vars, env)) END;
			RETURN SymList(m, pd.body, vars, env, guards, depth + 1, why)
		| x: A.If DO
			(* IF c1 THEN b1 ELSIF ... ELSE b0 END: значения — ITE; охраны внутри ветвей не поддержаны *)
			e1 := env.Copy(); g1 := A.NewList();
			IF ~SymList(m, x.elseBody, vars, e1, g1, depth, why) THEN RETURN FALSE END;
			FOR i := x.branches.len - 1 TO 0 BY -1 DO
				br := x.branches.Get(i)(A.IfBranch);
				IF HasCallE(br.cond) THEN why := ObvStr.New("a call in an IF condition"); RETURN FALSE END;
				e2 := env.Copy(); g2 := A.NewList();
				IF ~SymList(m, br.body, vars, e2, g2, depth, why) THEN RETURN FALSE END;
				IF (g1.len > 0) OR (g2.len > 0) THEN why := ObvStr.New("a guarded call inside IF"); RETURN FALSE END;
				c := Subst(br.cond, vars, env);
				FOR j := 0 TO vars.len - 1 DO
					IF e2.Get(j) # e1.Get(j) THEN e1.Set(j, ITE(c, e2.Get(j)(A.Expr), e1.Get(j)(A.Expr))) END
				END
			END;
			FOR j := 0 TO vars.len - 1 DO env.Set(j, e1.Get(j)) END;
			RETURN TRUE
		| x: A.Assert DO
			IF x.ghost OR tlaArrays THEN RETURN TRUE END;	(* ASSERT шага — обязательство верификатора (доказано), на состояние не влияет *)
			why := ObvStr.New("ASSERT in a step"); RETURN FALSE
		ELSE why := ObvStr.New("a statement other than assignment, INC/DEC, IF or a call of a parameterless procedure"); RETURN FALSE
		END
	END SymStmt;

	PROCEDURE SymList (m: A.Module; l: A.List; vars: A.Names; env: A.List; guards: A.List; depth: INTEGER; VAR why: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN TRUE END;
		FOR i := 0 TO l.len - 1 DO IF ~SymStmt(m, l.Get(i), vars, env, guards, depth, why) THEN RETURN FALSE END END;
		RETURN TRUE
	END SymList;

	PROCEDURE StepRel* (m: A.Module; pd: A.ProcDecl; OUT guard: A.Expr; OUT vals: A.List; OUT why: Str): BOOLEAN;
	(** шаг pd (16.3) над sysVars: охрана (requires и охраны вызванных процедур; NIL — TRUE) и новые значения
		(параллельно sysVars, выражения над старыми); FALSE — тело не сводится (why) *)
		VAR i: INTEGER; guards, env: A.List; vars, undef: A.Names; vd: A.VarDecl;
	BEGIN
		guard := NIL; vals := A.NewList(); why := NIL;
		IF (pd.params.len > 0) & ~tlaArrays THEN why := ObvStr.New("a step with parameters"); RETURN FALSE END;
		(* скалярные локальные шага — промежуточные значения (16.4: код узла в шаге); до присваивания — "?" *)
		vars := A.NewNames(); env := A.NewList(); undef := A.NewNames(); undef.Add(ObvStr.New("?"));
		FOR i := 0 TO sysVars.len - 1 DO vars.Add(sysVars.Get(i)); env.Add(A.NewIdent(sysVars.Get(i), pd.line, pd.col)) END;
		IF tlaArrays & (pd.vars # NIL) THEN
			FOR i := 0 TO pd.vars.len - 1 DO
				vd := pd.vars.Get(i)(A.VarDecl);
				IF ~(vd.type IS A.ArrayType) & (vars.Index(vd.name^) < 0) THEN vars.Add(vd.name); env.Add(A.NewIdent(ObvStr.New("?"), pd.line, pd.col)) END
			END
		END;
		guards := A.NewList(); guard := ReqOf(pd);
		IF ~SymList(m, pd.body, vars, env, guards, 0, why) THEN RETURN FALSE END;
		FOR i := 0 TO sysVars.len - 1 DO
			IF UsesIn(env.Get(i)(A.Expr), undef) # NIL THEN why := ObvStr.New("a local read before assignment"); RETURN FALSE END;
			vals.Add(env.Get(i))
		END;
		FOR i := 0 TO guards.len - 1 DO
			IF UsesIn(guards.Get(i)(A.Expr), undef) # NIL THEN why := ObvStr.New("a local read before assignment"); RETURN FALSE END
		END;
		FOR i := 0 TO guards.len - 1 DO
			IF guard = NIL THEN guard := guards.Get(i)(A.Expr) ELSE guard := A.NewBinOp(ObvStr.New("&"), guard, guards.Get(i)(A.Expr), pd.line, pd.col) END
		END;
		RETURN TRUE
	END StepRel;

	PROCEDURE InitRel* (m: A.Module; OUT vals: A.List; OUT why: Str): BOOLEAN;
	(** начальное состояние: тело модуля (без политики) — присваивания sysVars выражениями без них; vals параллельно sysVars,
		NIL — не задана *)
		VAR i: INTEGER; guards: A.List; env: A.List; mark: A.Ident;
	BEGIN
		vals := A.NewList(); why := NIL; env := A.NewList();
		mark := A.NewIdent(ObvStr.New("?"), m.line, m.col);
		FOR i := 0 TO sysVars.len - 1 DO
			IF tlaArrays & (ArrLen(m, sysVars.Get(i)^) > 0) THEN env.Add(Call3("$ARR", IntL(ArrLen(m, sysVars.Get(i)^), m.line, m.col), NIL, NIL))
			ELSE env.Add(mark)
			END
		END;
		guards := A.NewList();
		IF ~SymList(m, m.body, sysVars, env, guards, 0, why) THEN RETURN FALSE END;
		FOR i := 0 TO sysVars.len - 1 DO
			IF tlaArrays & (ArrLen(m, sysVars.Get(i)^) > 0) THEN	(* массив — только если тело задаёт все элементы *)
				IF ArrFull(m, env.Get(i)(A.Expr), ArrLen(m, sysVars.Get(i)^)) THEN vals.Add(env.Get(i)) ELSE vals.Add(NIL) END
			ELSIF (env.Get(i) = mark) OR (UsesIn(env.Get(i)(A.Expr), sysVars) # NIL) THEN vals.Add(NIL) ELSE vals.Add(env.Get(i)) END
		END;
		RETURN TRUE
	END InitRel;

	PROCEDURE StubText (m: A.Module; e: A.Expr; b: ObvStr.Builder);
	(* выражение машины для заглушки: константы — литералы, "$EXCEPT"/"$ARR" (массивы, F.tlaArrays) — EXCEPT/ARR *)
		VAR nn: A.Names; nv: A.List;
	BEGIN
		nn := A.NewNames(); nv := A.NewList();
		nn.Add(ObvStr.New("$EXCEPT")); nv.Add(A.NewIdent(ObvStr.New("EXCEPT"), e.line, e.col));
		nn.Add(ObvStr.New("$ARR")); nv.Add(A.NewIdent(ObvStr.New("ARR"), e.line, e.col));
		Text(Subst(FoldConsts(m, e), nn, nv), b)
	END StubText;

	PROCEDURE HasArr (e: A.Expr): BOOLEAN;
	(* в e есть "$EXCEPT"/"$ARR" *)
		VAR nn: A.Names;
	BEGIN
		nn := A.NewNames(); nn.Add(ObvStr.New("$EXCEPT")); nn.Add(ObvStr.New("$ARR"));
		RETURN UsesIn(e, nn) # NIL
	END HasArr;

	PROCEDURE CarrySteps (m: A.Module);
	(* 16.3 в заглушку: (*@ machine-state: v1 a[n] *), (*@ machine-init: v1 := e1; ... *), (*@ machine-step: P(p1, p2) | охрана | v := e; ... *),
		(*@ machine-inv: SystemInv *) (уточнение между модулями: Formal.RefinesModule клиента, 16.4); массивы и шаги с
		параметрами — символьное выполнение как в extract-tla (a[i] := v — EXCEPT(a, i, v), начальный массив — ARR(n)) *)
		VAR i, k: INTEGER; b: ObvStr.Builder; pd: A.ProcDecl; g, ens, x: A.Expr; vals, olds: A.List; why: Str; r: Carried; first, arr, tla0: BOOLEAN;
			oe: A.OldExpr;
	BEGIN
		tla0 := tlaArrays; tlaArrays := TRUE;
		b := ObvStr.NewBuilder();
		FOR k := 0 TO sysVars.len - 1 DO
			IF k > 0 THEN b.Char(" ") END; b.AddStr(sysVars.Get(k));
			IF ArrLen(m, sysVars.Get(k)^) > 0 THEN b.Char("["); b.Int(ArrLen(m, sysVars.Get(k)^)); b.Char("]") END
		END;
		r := Carry(ObvStr.New("system"), "machine-state", m.line); r.ann.Add(A.NewAnnotation(b.Done(), m.line, m.col));
		IF InitRel(m, vals, why) THEN
			b := ObvStr.NewBuilder(); first := TRUE;
			FOR k := 0 TO sysVars.len - 1 DO
				IF vals.Get(k) # NIL THEN
					IF ~first THEN b.Add("; ") END; first := FALSE;
					b.AddStr(sysVars.Get(k)); b.Add(" := "); StubText(m, vals.Get(k)(A.Expr), b)
				END
			END;
			r := Carry(ObvStr.New("system"), "machine-init", m.line); r.ann.Add(A.NewAnnotation(b.Done(), m.line, m.col))
		END;
		IF sysInv # NIL THEN
			b := ObvStr.NewBuilder(); StubText(m, sysInv, b);
			r := Carry(ObvStr.New("system"), "machine-inv", m.line); r.ann.Add(A.NewAnnotation(b.Done(), m.line, m.col))
		END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF pd.exported & (steps.Index(pd.name^) >= 0) & StepRel(m, pd, g, vals, why) THEN
				b := ObvStr.NewBuilder(); b.AddStr(pd.name);
				IF pd.params.len > 0 THEN
					b.Char("(");
					FOR k := 0 TO pd.params.len - 1 DO IF k > 0 THEN b.Add(", ") END; b.AddStr(pd.params.Get(k)(A.Param).name) END;
					b.Char(")")
				END;
				b.Add(" | ");
				IF g = NIL THEN b.Add("TRUE") ELSE StubText(m, g, b) END;
				b.Add(" |"); first := TRUE; arr := FALSE;
				FOR k := 0 TO sysVars.len - 1 DO
					IF ~((vals.Get(k) IS A.Ident) & (vals.Get(k)(A.Ident).name^ = sysVars.Get(k)^)) THEN
						IF ~first THEN b.Char(";") END; first := FALSE;
						b.Char(" "); b.AddStr(sysVars.Get(k)); b.Add(" := "); StubText(m, vals.Get(k)(A.Expr), b);
						IF HasArr(vals.Get(k)(A.Expr)) THEN arr := TRUE END
					END
				END;
				r := Carry(pd.name, "machine-step", pd.line); r.ann.Add(A.NewAnnotation(b.Done(), pd.line, pd.col));
				(* действие шага — постусловие для клиентов заглушки (выведено из тела; сам модуль его не проверяет — это его тело);
					шаг над массивами — только machine-step *)
				IF ~arr THEN
					olds := A.NewList();
					FOR k := 0 TO sysVars.len - 1 DO NEW(oe); oe.inner := A.NewIdent(sysVars.Get(k), pd.line, pd.col); A.SetPos(oe, pd.line, pd.col); olds.Add(oe) END;
					ens := NIL;
					FOR k := 0 TO sysVars.len - 1 DO
						x := Eq(A.NewIdent(sysVars.Get(k), pd.line, pd.col), Subst(FoldConsts(m, vals.Get(k)(A.Expr)), sysVars, olds), pd.line, pd.col);
						IF ens = NIL THEN ens := x ELSE ens := A.NewBinOp(ObvStr.New("&"), ens, x, pd.line, pd.col) END
					END;
					IF ens # NIL THEN r := Carry(pd.name, "ensures", pd.line); r.ann.Add(ClauseText("ensures", ens)); r.exprs.Add(ens) END
				END
			END
		END;
		tlaArrays := tla0
	END CarrySteps;

	PROCEDURE AddWord (l: A.Names; k: INTEGER; w: Str);
	(* l[k] — " M1 M2 ": добавить вид w *)
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Char(" "); b.AddStr(w); b.Char(" ");
		IF ~Has(l.Get(k)^, b.Done()^) THEN
			b := ObvStr.NewBuilder(); b.AddStr(l.Get(k)); b.AddStr(w); b.Char(" "); l.Set(k, b.Done())
		END
	END AddWord;

	PROCEDURE SideIdx (mc: Machine; side: Str): INTEGER;
		VAR k: INTEGER;
	BEGIN
		k := mc.sides.Index(side^);
		IF k < 0 THEN mc.sides.Add(side); mc.sends.Add(ObvStr.New(" ")); mc.recvs.Add(ObvStr.New(" ")); k := mc.sides.len - 1 END;
		RETURN k
	END SideIdx;

	PROCEDURE SideOf (pr: A.ProcDecl; e: A.Expr): Str;
	(* сторона диалога: тип корня выражения состояния (параметр, локальная, глобальная); NIL — не определена *)
		VAR r: A.Expr; kind: INTEGER;
	BEGIN
		IF ~(e IS A.Field) THEN RETURN NIL END;
		r := Root(e); IF ~(r IS A.Ident) THEN RETURN NIL END;
		RETURN DeclType(pr, r(A.Ident).name, kind)
	END SideOf;

	PROCEDURE FieldKey (pr: A.ProcDecl; e: A.Expr): Str;
	(* поле состояния: "T.f" (T — тип корня), иначе "f" *)
		VAR t: Str;
	BEGIN
		t := SideOf(pr, e); IF t # NIL THEN RETURN Dot(t, e(A.Field).name) END;
		RETURN e(A.Field).name
	END FieldKey;

	PROCEDURE MachineText (mc: Machine): Str;
	(* для заглушки: "Chan idle=0 wait=1 | -> idle; idle -> wait : Req; ..." *)
		VAR b: ObvStr.Builder; k: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); b.AddStr(mc.name);
		FOR k := 0 TO mc.states.len - 1 DO b.Char(" "); b.AddStr(mc.states.Get(k)); b.Char("="); b.Int(SHORT(mc.vals[k])) END;
		b.Add(" |");
		IF mc.init.len > 0 THEN
			b.Add(" ->"); FOR k := 0 TO mc.init.len - 1 DO IF k > 0 THEN b.Add(" |") END; b.Char(" "); b.AddStr(mc.init.Get(k)) END; b.Char(";")
		END;
		FOR k := 0 TO mc.from.len - 1 DO
			b.Char(" "); b.AddStr(mc.from.Get(k)); b.Add(" -> "); b.AddStr(mc.to.Get(k));
			IF mc.label.Get(k)^ # "" THEN b.Add(" : "); b.AddStr(mc.label.Get(k)) END;
			b.Char(";")
		END;
		RETURN b.Done()
	END MachineText;

	PROCEDURE^ EdgeList (pr: A.ProcDecl; l: A.List; fields: A.Names; fmc: A.List; covered: A.Names): A.List;

	PROCEDURE EdgeStmts (pr: A.ProcDecl; s: ANYPTR; fields: A.Names; fmc: A.List; covered: A.Names);
	(* тела составных операторов: проверки рёбер у записей полей состояния *)
		VAR j: INTEGER;
	BEGIN
		WITH s: A.If DO
			FOR j := 0 TO s.branches.len - 1 DO s.branches.Get(j)(A.IfBranch).body := EdgeList(pr, s.branches.Get(j)(A.IfBranch).body, fields, fmc, covered) END;
			s.elseBody := EdgeList(pr, s.elseBody, fields, fmc, covered)
		| s: A.While DO s.body := EdgeList(pr, s.body, fields, fmc, covered)
		| s: A.Repeat DO s.body := EdgeList(pr, s.body, fields, fmc, covered)
		| s: A.For DO s.body := EdgeList(pr, s.body, fields, fmc, covered)
		| s: A.Loop DO s.body := EdgeList(pr, s.body, fields, fmc, covered)
		| s: A.Case DO
			FOR j := 0 TO s.branches.len - 1 DO s.branches.Get(j)(A.CaseBranch).body := EdgeList(pr, s.branches.Get(j)(A.CaseBranch).body, fields, fmc, covered) END;
			s.elseBody := EdgeList(pr, s.elseBody, fields, fmc, covered)
		| s: A.With DO
			FOR j := 0 TO s.branches.len - 1 DO s.branches.Get(j)(A.WithBranch).body := EdgeList(pr, s.branches.Get(j)(A.WithBranch).body, fields, fmc, covered) END;
			s.elseBody := EdgeList(pr, s.elseBody, fields, fmc, covered)
		ELSE
		END
	END EdgeStmts;

	PROCEDURE EdgeList (pr: A.ProcDecl; l: A.List; fields: A.Names; fmc: A.List; covered: A.Names): A.List;
	(* 16.1: запись x.f := v поля состояния f в процедуре без Formal.To/Msg/Send/Recv над f — призрачная проверка перед ней:
		v — начальное состояние ("-> s") или x.f -> v — ребро машины (или на месте); метка "machine: edge M (f)" *)
		VAR out: A.List; i, k: INTEGER; x: ANYPTR; tg: A.Expr; mc: Machine; pk: A.Assert; c: Ctx; e: A.Expr; b: ObvStr.Builder; key: Str;
	BEGIN
		IF l = NIL THEN RETURN NIL END;
		out := A.NewList();
		FOR i := 0 TO l.len - 1 DO
			x := l.Get(i);
			IF (x IS A.Assign) & (x(A.Assign).target IS A.Field) THEN
				tg := x(A.Assign).target; key := FieldKey(pr, tg); k := fields.Index(key^);
				IF k < 0 THEN key := tg(A.Field).name; k := fields.Index(key^) END;	(* поле без типа корня (элемент массива и т. п.) *)
				IF (k >= 0) & (covered.Index(Dot(pr.name, key)^) < 0) & (covered.Index(Dot(pr.name, tg(A.Field).name)^) < 0) THEN
					mc := fmc.Get(k)(Machine);
					IF HasCallE(x(A.Assign).value) OR HasCallE(tg) THEN
						FailN("Formal: state field ", tg(A.Field).name, " is written with a call in the value or the designator: assign the value to a local first (16.1 edge check)", x(A.Node).line, x(A.Node).col);
						RETURN l
					END;
					c := NewCtx(pr);
					e := Or(Member(mc, x(A.Assign).value, mc.init, x(A.Node).line, x(A.Node).col),
						EdgeExpr(mc, tg, x(A.Assign).value, "", TRUE, x(A.Node).line, x(A.Node).col), x(A.Node).line, x(A.Node).col);
					IF mc.init.len = 0 THEN e := EdgeExpr(mc, tg, x(A.Assign).value, "", TRUE, x(A.Node).line, x(A.Node).col) END;
					e := Clause(c, e, FALSE, FALSE); IF err # NIL THEN RETURN l END;
					NEW(pk); pk.cond := e; pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, x(A.Node).line, x(A.Node).col);
					b := ObvStr.NewBuilder(); b.Add("machine: edge "); b.AddStr(mc.name); b.Add(" ("); b.AddStr(tg(A.Field).name); b.Char(")");
					pk.tag := b.Done(); out.Add(pk)
				END
			ELSE EdgeStmts(pr, x, fields, fmc, covered)
			END;
			out.Add(x)
		END;
		RETURN out
	END EdgeList;

	PROCEDURE EdgeProcs (procs: A.List; fields: A.Names; fmc: A.List; covered: A.Names);
		VAR i: INTEGER; pd: A.ProcDecl;
	BEGIN
		FOR i := 0 TO procs.len - 1 DO
			pd := procs.Get(i)(A.ProcDecl);
			IF pd.body # NIL THEN pd.body := EdgeList(pd, pd.body, fields, fmc, covered) END;
			IF err # NIL THEN RETURN END;
			IF pd.nested # NIL THEN EdgeProcs(pd.nested, fields, fmc, covered) END
		END
	END EdgeProcs;

	PROCEDURE HasType (m: A.Module; n: Str): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO m.types.len - 1 DO IF m.types.Get(i)(A.TypeDecl).name^ = n^ THEN RETURN TRUE END END;
		RETURN FALSE
	END HasType;

	PROCEDURE^ TellList (pr: A.ProcDecl; l: A.List): A.List;

	PROCEDURE TellStmts (pr: A.ProcDecl; s: ANYPTR);
		VAR j: INTEGER;
	BEGIN
		WITH s: A.If DO
			FOR j := 0 TO s.branches.len - 1 DO s.branches.Get(j)(A.IfBranch).body := TellList(pr, s.branches.Get(j)(A.IfBranch).body) END;
			s.elseBody := TellList(pr, s.elseBody)
		| s: A.While DO s.body := TellList(pr, s.body)
		| s: A.Repeat DO s.body := TellList(pr, s.body)
		| s: A.For DO s.body := TellList(pr, s.body)
		| s: A.Loop DO s.body := TellList(pr, s.body)
		| s: A.Case DO
			FOR j := 0 TO s.branches.len - 1 DO s.branches.Get(j)(A.CaseBranch).body := TellList(pr, s.branches.Get(j)(A.CaseBranch).body) END;
			s.elseBody := TellList(pr, s.elseBody)
		| s: A.With DO
			FOR j := 0 TO s.branches.len - 1 DO s.branches.Get(j)(A.WithBranch).body := TellList(pr, s.branches.Get(j)(A.WithBranch).body) END;
			s.elseBody := TellList(pr, s.elseBody)
		ELSE
		END
	END TellStmts;

	PROCEDURE TellList (pr: A.ProcDecl; l: A.List): A.List;
	(* 16.4: вызов Tell(to, msg, ...) процедуры отправки машины M (Formal.Tells) — призрачная проверка перед ним: письмо —
		вид, который принимает сторона M типа to: (msg IS K1) OR ... по видам F.Recv этой стороны (вид — тип письма
		с тем же именем); метка "machine: tell M: message to T not accepted" *)
		VAR out: A.List; i, k, kind, j, q: INTEGER; x: ANYPTR; cs: A.CallStmt; mc: Machine; side, t: Str; e, msg: A.Expr;
			pk: A.Assert; b: ObvStr.Builder; c: Ctx;
	BEGIN
		IF l = NIL THEN RETURN NIL END;
		out := A.NewList();
		FOR i := 0 TO l.len - 1 DO
			x := l.Get(i);
			IF (x IS A.CallStmt) & (x(A.CallStmt).callee IS A.Ident) & (tellP.Index(x(A.CallStmt).callee(A.Ident).name^) >= 0) THEN
				cs := x(A.CallStmt); k := tellP.Index(cs.callee(A.Ident).name^); mc := FindMachine(tellM.Get(k));
				IF (cs.args.len < 2) OR ~(cs.args.Get(0) IS A.Ident) THEN
					FailN("Formal.Tells: a call of ", cs.callee(A.Ident).name, " needs an actor variable or parameter as the first argument and the message as the second", cs.line, cs.col); RETURN l
				END;
				side := DeclType(pr, cs.args.Get(0)(A.Ident).name, kind);
				IF side = NIL THEN FailN("Formal.Tells: the type of the actor ", cs.args.Get(0)(A.Ident).name, " is not known", cs.line, cs.col); RETURN l END;
				msg := cs.args.Get(1)(A.Expr);
				IF HasCallE(msg) THEN Fail("Formal.Tells: the message is a call: assign it to a local first", cs.line, cs.col); RETURN l END;
				e := NIL; j := mc.sides.Index(side^);
				IF j >= 0 THEN
					q := 0; t := Tok(mc.recvs.Get(j), q);
					WHILE t # NIL DO
						IF HasType(ownMod, t) THEN e := Or(e, A.NewBinOp(ObvStr.New("IS"), msg, A.NewIdent(t, cs.line, cs.col), cs.line, cs.col), cs.line, cs.col) END;
						t := Tok(mc.recvs.Get(j), q)
					END
				END;
				IF e = NIL THEN e := BoolL(FALSE, cs.line, cs.col) END;
				c := NewCtx(pr); e := Clause(c, e, FALSE, FALSE); IF err # NIL THEN RETURN l END;
				NEW(pk); pk.cond := e; pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, cs.line, cs.col);
				b := ObvStr.NewBuilder(); b.Add("machine: tell "); b.AddStr(mc.name); b.Add(": message to "); b.AddStr(side); b.Add(" not accepted");
				pk.tag := b.Done(); out.Add(pk)
			ELSE TellStmts(pr, x)
			END;
			out.Add(x)
		END;
		RETURN out
	END TellList;

	PROCEDURE TellProcs (procs: A.List);
		VAR i: INTEGER; pd: A.ProcDecl;
	BEGIN
		FOR i := 0 TO procs.len - 1 DO
			pd := procs.Get(i)(A.ProcDecl);
			IF pd.body # NIL THEN pd.body := TellList(pd, pd.body) END;
			IF err # NIL THEN RETURN END;
			IF pd.nested # NIL THEN TellProcs(pd.nested) END
		END
	END TellProcs;

	PROCEDURE Dual (m: A.Module; mc: Machine);
	(* 16.2: две стороны диалога машины mc (свои и из заглушек): что шлёт одна, принимает другая, и наоборот;
		расхождение — призрачная проверка FALSE в конце тела модуля "machine: dual M: X sends Msg, Y does not receive it" *)
		VAR a, z, j, i: INTEGER; t: Str; pk: A.Assert; b: ObvStr.Builder; snd, rcv: Str;
	BEGIN
		IF mc.sides.len # 2 THEN RETURN END;
		FOR a := 0 TO 1 DO
			z := 1 - a;
			FOR i := 0 TO 1 DO	(* i = 0: отправленное a принимает z; i = 1: принятое a отправляет z *)
				IF i = 0 THEN snd := mc.sends.Get(a); rcv := mc.recvs.Get(z) ELSE snd := mc.recvs.Get(a); rcv := mc.sends.Get(z) END;
				j := 0; t := Tok(snd, j);
				WHILE t # NIL DO
					b := ObvStr.NewBuilder(); b.Char(" "); b.AddStr(t); b.Char(" ");
					IF ~Has(rcv^, b.Done()^) THEN
						b := ObvStr.NewBuilder(); b.Add("machine: dual "); b.AddStr(mc.name); b.Add(": "); b.AddStr(mc.sides.Get(a));
						IF i = 0 THEN b.Add(" sends ") ELSE b.Add(" receives ") END; b.AddStr(t); b.Add(", "); b.AddStr(mc.sides.Get(z));
						IF i = 0 THEN b.Add(" does not receive it") ELSE b.Add(" does not send it") END;
						NEW(pk); pk.cond := BoolL(FALSE, mc.line, mc.col); pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, mc.line, mc.col);
						pk.tag := b.Done(); m.body.Add(pk)
					END;
					t := Tok(snd, j)
				END
			END
		END
	END Dual;

	PROCEDURE StepMark (r: A.Expr): A.Expr;
	(* ITE(TRUE, r, FALSE): постусловие уточнения — ObvVc даёт метку "machine: refines step P" *)
	BEGIN
		RETURN ITE(BoolL(TRUE, r.line, r.col), r, BoolL(FALSE, r.line, r.col))
	END StepMark;

	PROCEDURE InitCheck (m: A.Module; cond: A.Expr; line, col: INTEGER);
	(* призрачная проверка "machine: refines init" в конце тела модуля *)
		VAR pd: A.ProcDecl; c: Ctx; e: A.Expr; pk: A.Assert;
	BEGIN
		NEW(pd); pd.name := ObvStr.New(""); pd.params := A.NewList(); pd.vars := A.NewList(); pd.consts := A.NewList();
		pd.types := A.NewList(); pd.body := A.NewList(); pd.annotations := A.NewList(); pd.nested := A.NewList();
		c := NewCtx(pd); e := Clause(c, cond, FALSE, FALSE); IF err # NIL THEN RETURN END;
		NEW(pk); pk.cond := e; pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, line, col);
		pk.tag := ObvStr.New("machine: refines init"); m.body.Add(pk)
	END InitCheck;

	PROCEDURE Trim (s: Str): Str;
		VAR i, j: INTEGER;
	BEGIN
		i := 0; WHILE (s[i] # 0X) & ObvStr.IsSpace(s[i]) DO INC(i) END;
		j := ObvStr.Len(s^); WHILE (j > i) & ObvStr.IsSpace(s[j - 1]) DO DEC(j) END;
		RETURN ObvStr.Sub(s^, i, j - i)
	END Trim;

	PROCEDURE Assigns (t: Str; avars: A.Names; vals: A.List; line: INTEGER): BOOLEAN;
	(* "v := e; w := f" -> vals[index v] := e (разбор specExpr); FALSE — ошибка *)
		VAR i, j, k, q: INTEGER; one, v: Str; e: A.Expr;
	BEGIN
		i := 0;
		WHILE t[i] # 0X DO
			j := i; WHILE (t[j] # 0X) & (t[j] # ";") DO INC(j) END;
			one := Trim(ObvStr.Sub(t^, i, j - i));
			IF one^ # "" THEN
				q := 0; WHILE (one[q] # 0X) & ~((one[q] = ":") & (one[q + 1] = "=")) DO INC(q) END;
				IF one[q] = 0X THEN RETURN FALSE END;
				v := Trim(ObvStr.Sub(one^, 0, q)); k := avars.Index(v^); IF k < 0 THEN RETURN FALSE END;
				e := specExpr(ObvStr.Sub(one^, q + 2, ObvStr.Len(one^) - q - 2), line); IF e = NIL THEN RETURN FALSE END;
				vals.Set(k, e)
			END;
			IF t[j] = ";" THEN i := j + 1 ELSE i := j END
		END;
		RETURN TRUE
	END Assigns;

	PROCEDURE RefinesModule (m: A.Module);
	(* 16.4 между модулями: Formal.RefinesModule("A"[, "P1 P2"]) + Formal.AbsVar("v", e) — абстрактная машина — модуль 16.3 A (его
		заглушка A.def в каталогах --stubs: (*@ machine-state/init/inv/step *)); каждая экспортная процедура (или только P1, P2) — шаг A
		на месте или разрешённый шаг (охрана и действие над значениями абстракции на входе): шаги без параметров — всегда, шаг с
		параметрами — со свидетелями Formal.RefinesStep("P", e1, ...) процедуры. Массив a[n] машины — n переменных a[0]..a[n-1]
		(Formal.AbsVar("a[k]", e) или Formal.AbsVar("a", arr) — a[k] = arr[k]); индекс-выражение — цепочка ITE по элементам.
		Formal.AbsHidden("h") — переменная A без образа в коде (история спецификации): её старое значение — любое (FORALL),
		новое не сравнивается (прямая симуляция с отношением, не функцией). Допущения: SystemInv A на входе (доказан в A:
		абстракция достижимого состояния кода — достижимое состояние A) и Formal.RefinesIf(c) процедуры. Тело модуля — начальное
		состояние A (не при списке процедур). Formal.RefinesPremise(c) — обязательство "machine: refines premise of P":
		SystemInv A и RefinesIf влекут c (отдельная процедура P_premise с параметрами P) *)
		VAR d, n, i, j, k, st, line, col, ne: INTEGER; dir, text, w, name, hdr: Str; raw: ObvBuf.Buffer; b: ObvStr.Builder; found, cur: BOOLEAN;
			avars, steps, hidN, ename: A.Names; alen, efirst: POINTER TO ARRAY OF INTEGER; eOld, eNew: A.List;
			stName: A.Names; stPar, stG, stV: A.List; vals: A.List; r, conj, g, inv, hyp, body, stut, base: A.Expr; c: Ctx; pd, pp: A.ProcDecl;
			initT, invT: Str; pars: A.Names; args: A.List; pk: A.Assert; v: LONGINT; ix: A.Index;

		PROCEDURE At (p: INTEGER; IN pat: ARRAY OF CHAR): BOOLEAN;
			VAR q: INTEGER;
		BEGIN
			q := 0; WHILE (pat[q] # 0X) & (p + q < n) & (text[p + q] = pat[q]) DO INC(q) END;
			RETURN pat[q] = 0X
		END At;

		PROCEDURE And (a, z: A.Expr): A.Expr;
		BEGIN
			IF a = NIL THEN RETURN z END; IF z = NIL THEN RETURN a END; RETURN A.NewBinOp(ObvStr.New("&"), a, z, line, col)
		END And;

		PROCEDURE Callee (e: A.Expr): Str;
		BEGIN
			IF (e IS A.CallExpr) & (e(A.CallExpr).callee IS A.Ident) THEN RETURN e(A.CallExpr).callee(A.Ident).name END;
			RETURN NIL
		END Callee;

		PROCEDURE ArrVar (e: A.Expr): INTEGER;
		(* индекс массива машины, если e — его имя; иначе -1 *)
			VAR k: INTEGER;
		BEGIN
			IF e IS A.Ident THEN k := avars.Index(e(A.Ident).name^); IF (k >= 0) & (alen[k] > 0) THEN RETURN k END END;
			RETURN -1
		END ArrVar;

		PROCEDURE Len (e: A.Expr): INTEGER;
		(* длина значения-массива (имя, EXCEPT, ITE, ARR); 0 — не массив *)
			VAR f: Str; k: INTEGER;
		BEGIN
			k := ArrVar(e); IF k >= 0 THEN RETURN alen[k] END;
			f := Callee(e);
			IF f = NIL THEN RETURN 0 END;
			IF (f^ = "EXCEPT") & (e(A.CallExpr).args.len = 3) THEN RETURN Len(e(A.CallExpr).args.Get(0)(A.Expr)) END;
			IF (f^ = "ITE") & (e(A.CallExpr).args.len = 3) THEN RETURN Len(e(A.CallExpr).args.Get(1)(A.Expr)) END;
			IF (f^ = "ARR") & (e(A.CallExpr).args.len = 1) & ConstVal(m, e(A.CallExpr).args.Get(0)(A.Expr), v, 0) THEN RETURN SHORT(v) END;
			RETURN 0
		END Len;

		PROCEDURE ^ Ex (e: A.Expr): A.Expr;

		PROCEDURE Cell (k: INTEGER): A.Expr;
		(* элемент k машины: старое значение (значение кода на входе; скрытое — связанная переменная) или текущее (cur) *)
		BEGIN
			IF cur & (eNew.Get(k) # NIL) THEN RETURN eNew.Get(k)(A.Expr) END;
			RETURN eOld.Get(k)(A.Expr)
		END Cell;

		PROCEDURE Elem (a: A.Expr; c: INTEGER): A.Expr;
		(* элемент c значения-массива a *)
			VAR f: Str; k: INTEGER; ce: A.CallExpr; ix: A.Expr;
		BEGIN
			k := ArrVar(a);
			IF k >= 0 THEN IF (c >= 0) & (c < alen[k]) THEN RETURN Cell(efirst[k] + c) END; RETURN IntL(0, line, col) END;
			f := Callee(a); ce := a(A.CallExpr);
			IF f^ = "EXCEPT" THEN
				ix := Ex(ce.args.Get(1)(A.Expr));
				IF ConstVal(m, ix, v, 0) THEN
					IF v = c THEN RETURN Ex(ce.args.Get(2)(A.Expr)) END; RETURN Elem(ce.args.Get(0)(A.Expr), c)
				END;
				RETURN ITE(Eq(ix, IntL(c, line, col), line, col), Ex(ce.args.Get(2)(A.Expr)), Elem(ce.args.Get(0)(A.Expr), c))
			ELSIF f^ = "ITE" THEN
				RETURN ITE(Ex(ce.args.Get(0)(A.Expr)), Elem(ce.args.Get(1)(A.Expr), c), Elem(ce.args.Get(2)(A.Expr), c))
			END;
			RETURN IntL(0, line, col)	(* ARR(n): элемент не задан (машина задаёт все) *)
		END Elem;

		PROCEDURE ArrAt (a, ix: A.Expr): A.Expr;
			VAR r: A.Expr; c, len: INTEGER;
		BEGIN
			len := Len(a);
			IF ConstVal(m, ix, v, 0) THEN RETURN Elem(a, SHORT(v)) END;
			r := Elem(a, len - 1);
			FOR c := len - 2 TO 0 BY -1 DO r := ITE(Eq(ix, IntL(c, line, col), line, col), Elem(a, c), r) END;
			RETURN r
		END ArrAt;

		PROCEDURE Ex (e: A.Expr): A.Expr;
		(* выражение машины -> выражение кода (переменные машины — образы абстракции) *)
			VAR k, i: INTEGER; ce: A.CallExpr; al: A.List;
		BEGIN
			IF e = NIL THEN RETURN NIL END;
			WITH e: A.Ident DO
				k := avars.Index(e.name^);
				IF (k >= 0) & (alen[k] = 0) THEN RETURN Cell(efirst[k]) END;
				RETURN e
			| e: A.Index DO
				IF Len(e.base) > 0 THEN RETURN ArrAt(e.base, Ex(e.index)) END;
				Fail("Formal.RefinesModule: an index of something other than an array of the machine in the stub", line, col); RETURN e
			| e: A.BinOp DO RETURN A.NewBinOp(e.op, Ex(e.left), Ex(e.right), e.line, e.col)
			| e: A.UnOp DO RETURN A.NewUnOp(e.op, Ex(e.operand), e.line, e.col)
			| e: A.CallExpr DO
				al := A.NewList(); FOR i := 0 TO e.args.len - 1 DO al.Add(Ex(e.args.Get(i)(A.Expr))) END;
				NEW(ce); ce^ := e^; ce.args := al; RETURN ce
			ELSE RETURN e
			END
		END Ex;

		PROCEDURE StepConj (s: INTEGER; wargs: A.List): A.Expr;
		(* охрана и действие шага s над образами; wargs — свидетели параметров (выражения кода на входе) *)
			VAR k, c, e0: INTEGER; nn: A.Names; nv, fv: A.List; conj, val: A.Expr; prs: A.Names;
		BEGIN
			prs := stPar.Get(s)(A.Names); nn := A.NewNames(); nv := A.NewList(); fv := A.NewList();
			FOR k := 0 TO prs.len - 1 DO
				nn.Add(prs.Get(k)); nv.Add(A.NewIdent(NewNameS("fsp"), line, col)); fv.Add(OldOf(wargs.Get(k + 1)(A.Expr), line, col))
			END;
			conj := Ex(Subst(stG.Get(s)(A.Expr), nn, nv));
			FOR k := 0 TO avars.len - 1 DO
				val := Subst(stV.Get(s)(A.List).Get(k)(A.Expr), nn, nv);
				IF alen[k] = 0 THEN
					IF eNew.Get(efirst[k]) # NIL THEN conj := And(conj, Eq(eNew.Get(efirst[k])(A.Expr), Ex(val), line, col)) END
				ELSE
					FOR c := 0 TO alen[k] - 1 DO
						e0 := efirst[k] + c;
						IF eNew.Get(e0) # NIL THEN conj := And(conj, Eq(eNew.Get(e0)(A.Expr), Elem(val, c), line, col)) END
					END
				END
			END;
			FOR k := 0 TO nv.len - 1 DO nn.Set(k, nv.Get(k)(A.Ident).name) END;
			RETURN Subst(conj, nn, fv)
		END StepConj;

		PROCEDURE Hidden (e: A.Expr): A.Expr;
		(* FORALL скрытые: e *)
			VAR q: A.QuantExpr;
		BEGIN
			IF hidN.len = 0 THEN RETURN e END;
			NEW(q); q.kind := ObvStr.New("forall"); q.vars := hidN; A.SetPos(q, line, col); q.domain := BoolL(TRUE, line, col); q.body := e;
			RETURN q
		END Hidden;

		PROCEDURE ProcExpr (l: A.Names; el: A.List; p: Str): A.Expr;
			VAR k: INTEGER;
		BEGIN
			k := l.Index(p^); IF k >= 0 THEN RETURN el.Get(k)(A.Expr) END; RETURN NIL
		END ProcExpr;

	BEGIN
		line := refModLine; col := refModCol; cur := FALSE;
		IF specExpr = NIL THEN Fail("Formal.RefinesModule: no expression parser", line, col); RETURN END;
		found := FALSE; d := 0; text := NIL;
		WHILE ~found & (stubDirs # NIL) & (d < stubDirs.len) DO
			dir := stubDirs.Get(d); n := ObvStr.Len(dir^);
			b := ObvStr.NewBuilder(); b.AddStr(dir); IF (n > 0) & (dir[n - 1] # "/") THEN b.Char("/") END; b.AddStr(refMod); b.Add(".def");
			raw := ObvBuf.New();
			IF ObvJsonIo.ReadFile(b.Done()^, raw) THEN found := TRUE; text := ObvStr.Decode(raw, TRUE) END;
			INC(d)
		END;
		IF ~found THEN FailN("Formal.RefinesModule: no stub ", refMod, ".def of the abstract machine in the --stubs directories", line, col); RETURN END;
		avars := A.NewNames(); initT := NIL; invT := NIL; steps := A.NewNames(); n := ObvStr.Len(text^); i := 0; ename := A.NewNames();
		NEW(alen, 256); NEW(efirst, 256); ne := 0;
		WHILE i < n DO
			IF At(i, "(*@") THEN
				j := i + 3; WHILE (j < n) & ~At(j, "*)") DO INC(j) END;
				k := i + 3; WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
				IF At(k, "machine-state:") THEN
					w := ObvStr.Sub(text^, k + 14, j - k - 14); st := 0; name := Tok(w, st);
					WHILE (name # NIL) & (avars.len < 256) DO
						avars.Add(name); alen[avars.len - 1] := 0; efirst[avars.len - 1] := ne;
						d := st; hdr := Tok(w, d);
						IF (hdr # NIL) & (hdr^ = "[") THEN
							hdr := Tok(w, d); alen[avars.len - 1] := 0;
							IF hdr # NIL THEN FOR st := 0 TO ObvStr.Len(hdr^) - 1 DO alen[avars.len - 1] := alen[avars.len - 1] * 10 + ORD(hdr[st]) - ORD("0") END END;
							hdr := Tok(w, d); st := d;
							FOR k := 0 TO alen[avars.len - 1] - 1 DO
								b := ObvStr.NewBuilder(); b.AddStr(name); b.Char("["); b.Int(k); b.Char("]"); ename.Add(b.Done()); INC(ne)
							END
						ELSE ename.Add(name); INC(ne)
						END;
						name := Tok(w, st)
					END
				ELSIF At(k, "machine-init:") THEN initT := ObvStr.Sub(text^, k + 13, j - k - 13)
				ELSIF At(k, "machine-inv:") THEN invT := ObvStr.Sub(text^, k + 12, j - k - 12)
				ELSIF At(k, "machine-step:") THEN steps.Add(ObvStr.Sub(text^, k + 13, j - k - 13))
				END;
				i := j + 2
			ELSE INC(i)
			END
		END;
		IF avars.len = 0 THEN FailN("Formal.RefinesModule: ", refMod, ".def has no (*@ machine-state *) (not a Formal.SystemState module)", line, col); RETURN END;
		(* образы элементов: AbsVar("a[k]") / AbsVar("a") / AbsHidden *)
		eOld := A.NewList(); eNew := A.NewList(); hidN := A.NewNames();
		FOR k := 0 TO avars.len - 1 DO
			FOR st := 0 TO MAX(alen[k], 1) - 1 DO
				j := absN.Index(ename.Get(efirst[k] + st)^);
				IF absHid.Index(avars.Get(k)^) >= 0 THEN
					IF (j >= 0) OR (absN.Index(avars.Get(k)^) >= 0) THEN FailN("Formal.AbsHidden: ", avars.Get(k), " also has a Formal.AbsVar", line, col); RETURN END;
					name := NewNameS("fhid"); hidN.Add(name); eOld.Add(A.NewIdent(name, line, col)); eNew.Add(NIL)
				ELSIF j >= 0 THEN eNew.Add(absE.Get(j)); eOld.Add(OldOf(absE.Get(j)(A.Expr), line, col))
				ELSIF (alen[k] > 0) & (absN.Index(avars.Get(k)^) >= 0) THEN
					NEW(ix); ix.base := absE.Get(absN.Index(avars.Get(k)^))(A.Expr); ix.index := IntL(st, line, col); A.SetPos(ix, line, col); g := ix;
					eNew.Add(g); eOld.Add(OldOf(g, line, col))
				ELSE FailN("Formal.RefinesModule: no Formal.AbsVar (or Formal.AbsHidden) for the abstract variable ", ename.Get(efirst[k] + st), "", line, col); RETURN
				END
			END
		END;
		FOR k := 0 TO absN.len - 1 DO
			IF (avars.Index(absN.Get(k)^) < 0) & (ename.Index(absN.Get(k)^) < 0) THEN FailN("Formal.AbsVar: ", absN.Get(k), " is not a system state variable of the abstract machine", line, col); RETURN END
		END;
		FOR k := 0 TO absHid.len - 1 DO
			IF avars.Index(absHid.Get(k)^) < 0 THEN FailN("Formal.AbsHidden: ", absHid.Get(k), " is not a system state variable of the abstract machine", line, col); RETURN END
		END;
		(* шаги: "P(p1, p2) | охрана | v := e; ..." *)
		stName := A.NewNames(); stPar := A.NewList(); stG := A.NewList(); stV := A.NewList();
		FOR i := 0 TO steps.len - 1 DO
			w := steps.Get(i);
			j := 0; WHILE (w[j] # 0X) & (w[j] # "|") DO INC(j) END; k := j + 1; WHILE (w[k] # 0X) & (w[k] # "|") DO INC(k) END;
			IF (w[j] = 0X) OR (w[k] = 0X) THEN FailN("Formal.RefinesModule: malformed (*@ machine-step *) in ", refMod, ".def", line, col); RETURN END;
			hdr := ObvStr.Sub(w^, 0, j); st := 0; name := Tok(hdr, st); pars := A.NewNames();
			IF name = NIL THEN FailN("Formal.RefinesModule: malformed (*@ machine-step *) in ", refMod, ".def", line, col); RETURN END;
			d := st; w := Tok(hdr, d);
			IF (w # NIL) & (w^ = "(") THEN
				w := Tok(hdr, d); WHILE (w # NIL) & (w^ # ")") DO pars.Add(w); w := Tok(hdr, d) END
			END;
			w := steps.Get(i);
			g := specExpr(ObvStr.Sub(w^, j + 1, k - j - 1), line);
			vals := A.NewList(); FOR st := 0 TO avars.len - 1 DO vals.Add(A.NewIdent(avars.Get(st), line, col)) END;
			IF (g = NIL) OR ~Assigns(ObvStr.Sub(w^, k + 1, ObvStr.Len(w^) - k - 1), avars, vals, line) THEN
				FailN("Formal.RefinesModule: cannot read a (*@ machine-step *) of ", refMod, ".def", line, col); RETURN
			END;
			stName.Add(name); stPar.Add(pars); stG.Add(g); stV.Add(vals)
		END;
		inv := NIL;
		IF invT # NIL THEN
			g := specExpr(invT, line); IF g = NIL THEN FailN("Formal.RefinesModule: cannot read (*@ machine-inv *) of ", refMod, ".def", line, col); RETURN END;
			inv := Ex(g); IF err # NIL THEN RETURN END
		END;
		(* заикание: образы не меняются; шаги без параметров — всегда *)
		stut := NIL; FOR k := 0 TO ename.len - 1 DO IF eNew.Get(k) # NIL THEN stut := And(stut, Eq(eNew.Get(k)(A.Expr), eOld.Get(k)(A.Expr), line, col)) END END;
		IF stut = NIL THEN stut := BoolL(TRUE, line, col) END;
		base := stut; args := A.NewList(); args.Add(NIL);
		FOR i := 0 TO stName.len - 1 DO IF stPar.Get(i)(A.Names).len = 0 THEN base := Or(base, StepConj(i, args), line, col) END END;
		IF err # NIL THEN RETURN END;
		FOR k := 0 TO rsProc.len - 1 DO
			i := stName.Index(rsStep.Get(k)^);
			IF i < 0 THEN FailN("Formal.RefinesStep: no step ", rsStep.Get(k), " in the abstract machine", line, col); RETURN END;
			IF stPar.Get(i)(A.Names).len # rsArgs.Get(k)(A.List).len - 1 THEN FailN("Formal.RefinesStep: wrong number of arguments of the step ", rsStep.Get(k), "", line, col); RETURN END
		END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF pd.exported & ((refProcs = NIL) OR (refProcs.Index(pd.name^) >= 0)) THEN
				r := base;
				FOR k := 0 TO rsProc.len - 1 DO
					IF rsProc.Get(k)^ = pd.name^ THEN r := Or(r, StepConj(stName.Index(rsStep.Get(k)^), rsArgs.Get(k)(A.List)), line, col) END
				END;
				hyp := inv; g := ProcExpr(riProc, riE, pd.name);
				IF g # NIL THEN args := A.NewList(); args.Add(g); hyp := And(hyp, NewCall(QName("OldBool")^, args, line, col)) END;
				IF hyp # NIL THEN body := A.NewBinOp(ObvStr.New("->"), hyp, r, line, col) ELSE body := r END;
				c := NewCtx(pd); ContractClause(c, "ensures", StepMark(Hidden(body)), TRUE, line); IF err # NIL THEN RETURN END;
				CarryParams(pd)
			END
		END;
		IF refProcs # NIL THEN
			FOR k := 0 TO refProcs.len - 1 DO
				pd := FindProc(m, refProcs.Get(k));
				IF (pd = NIL) OR ~pd.exported THEN FailN("Formal.RefinesModule: no exported procedure ", refProcs.Get(k), " in this module", line, col); RETURN END
			END
		END;
		(* RefinesPremise: процедура P_premise с параметрами P, тело — призрачная проверка FORALL скрытые: inv & RefinesIf -> c (inv над текущими образами) *)
		cur := TRUE;
		IF invT # NIL THEN inv := Ex(specExpr(invT, line)) END;
		FOR k := 0 TO rpProc.len - 1 DO
			pd := FindProc(m, rpProc.Get(k));
			IF pd # NIL THEN
				hyp := inv; g := ProcExpr(riProc, riE, pd.name); hyp := And(hyp, g);
				IF hyp # NIL THEN body := A.NewBinOp(ObvStr.New("->"), hyp, rpE.Get(k)(A.Expr), line, col) ELSE body := rpE.Get(k)(A.Expr) END;
				NEW(pp); A.SetPos(pp, pd.line, pd.col);
				b := ObvStr.NewBuilder(); b.AddStr(pd.name); b.Add("_premise"); pp.name := b.Done();
				pp.params := pd.params; pp.vars := pd.vars; pp.consts := A.NewList(); pp.types := A.NewList(); pp.body := A.NewList();
				pp.annotations := A.NewList(); pp.nested := A.NewList(); pp.exported := FALSE;
				c := NewCtx(pp); g := Clause(c, Hidden(body), FALSE, FALSE); IF err # NIL THEN RETURN END;
				NEW(pk); pk.cond := g; pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, pd.line, pd.col);
				b := ObvStr.NewBuilder(); b.Add("machine: refines premise of "); b.AddStr(pd.name); pk.tag := b.Done();
				pp.body.Add(pk); m.procs.Add(pp)
			END
		END;
		cur := FALSE;
		IF (initT # NIL) & (refProcs = NIL) THEN
			vals := A.NewList(); FOR st := 0 TO avars.len - 1 DO vals.Add(NIL) END;
			IF ~Assigns(initT, avars, vals, line) THEN FailN("Formal.RefinesModule: cannot read (*@ machine-init *) of ", refMod, ".def", line, col); RETURN END;
			conj := NIL;
			FOR st := 0 TO avars.len - 1 DO
				IF vals.Get(st) # NIL THEN
					IF alen[st] = 0 THEN
						IF eNew.Get(efirst[st]) # NIL THEN conj := And(conj, Eq(eNew.Get(efirst[st])(A.Expr), vals.Get(st)(A.Expr), line, col)) END
					ELSE
						FOR k := 0 TO alen[st] - 1 DO
							IF eNew.Get(efirst[st] + k) # NIL THEN conj := And(conj, Eq(eNew.Get(efirst[st] + k)(A.Expr), Elem(vals.Get(st)(A.Expr), k), line, col)) END
						END
					END
				END
			END;
			IF conj # NIL THEN InitCheck(m, conj, line, col) END
		END
	END RefinesModule;

	PROCEDURE LiveMark (r: A.Expr; enabled: BOOLEAN): A.Expr;
	(* ITE(FALSE, enabled, r): постусловие живости — ObvVc даёт метку "machine: liveness enabled after P" / "machine: liveness progress of P" *)
	BEGIN
		RETURN ITE(BoolL(FALSE, r.line, r.col), BoolL(enabled, r.line, r.col), r)
	END LiveMark;

	PROCEDURE Lex (meas, olds: A.List; strict: BOOLEAN; line, col: INTEGER): A.Expr;
	(* лексикографически (v1, ..., vk) < (o1, ..., ok) (strict) или <=: v1 < o1 OR (v1 = o1) & (...), последняя — < или <= *)
		VAR i: INTEGER; r: A.Expr;
	BEGIN
		i := meas.len - 1;
		IF strict THEN r := A.NewBinOp(ObvStr.New("<"), meas.Get(i)(A.Expr), olds.Get(i)(A.Expr), line, col)
		ELSE r := A.NewBinOp(ObvStr.New("<="), meas.Get(i)(A.Expr), olds.Get(i)(A.Expr), line, col)
		END;
		WHILE i > 0 DO
			DEC(i);
			r := Or(A.NewBinOp(ObvStr.New("<"), meas.Get(i)(A.Expr), olds.Get(i)(A.Expr), line, col),
				A.NewBinOp(ObvStr.New("&"), Eq(meas.Get(i)(A.Expr), olds.Get(i)(A.Expr), line, col), r, line, col), line, col)
		END;
		RETURN r
	END Lex;

	PROCEDURE LiveGoal1 (m: A.Module; lg: LiveGoal; nonSys: A.Names; olds: A.List);
	(* обязательства одной цели (16.5, state-machines.md, 10): H = ~goal (& pre у LeadsTo), F — множество справедливых шагов
		(слабая справедливость множества как целого: WF_vars(F1 \/ ... \/ Fk), шаг с параметрами — \E p: Fi(p)), мера —
		лексикографическая (v1, ..., vk) над N^k.
		(1) в каждом достижимом состоянии (тело модуля, выход каждого шага): ~H OR все vi >= 0 & (охрана F1[p:=w] OR ...);
		(2) каждый шаг P: old(H) -> goal OR (pre &) мера не растёт; справедливый шаг — строго убывает.
		Если H наступило и goal не наступает никогда, по (2) H держится всегда (у LeadsTo pre не теряется до goal), по (1)
		действие F1 \/ ... включено непрерывно, по WF совершается бесконечно часто и каждый раз уменьшает меру в N^k,
		остальные шаги её не увеличивают — бесконечно убывающая цепочка, противоречие *)
		VAR i, k, j: INTEGER; pd, fp: A.ProcDecl; omeas, ws, pn: A.List; pnames: A.Names; enabled, prog, og, opre, g, dis, nn: A.Expr;
			c: Ctx; pk: A.Assert; line, col: INTEGER; t: Str;
	BEGIN
		line := lg.line; col := lg.col;
		IF (lg.meas.len = 0) OR (lg.fair.len = 0) THEN
			Fail("Formal.Eventually/Formal.LeadsTo: a goal needs a measure and fair steps after it (Formal.Progress, Formal.Fair)", line, col); RETURN
		END;
		dis := NIL;
		FOR j := 0 TO lg.fair.len - 1 DO
			fp := FindProc(m, lg.fair.Get(j)); ws := lg.wit.Get(j)(A.List);
			IF (fp = NIL) OR (steps.Index(lg.fair.Get(j)^) < 0) THEN
				FailN("Formal.Fair: ", lg.fair.Get(j), " is not a step (Formal.Step)", line, col); RETURN
			END;
			IF ws.len # fp.params.len THEN
				FailN("Formal.FairAt: the fair step ", lg.fair.Get(j), " needs one witness per parameter (Formal.FairAt(step, e) for each, in order)", line, col); RETURN
			END;
			pnames := A.NewNames(); pn := A.NewList();
			FOR k := 0 TO fp.params.len - 1 DO
				pnames.Add(fp.params.Get(k)(A.Param).name); pn.Add(ws.Get(k))
			END;
			t := UsesInList(ws, nonSys);
			IF t # NIL THEN FailN("Formal.FairAt: a witness may use only Formal.SystemState, not ", t, "", line, col); RETURN END;
			g := ReqOf(fp); IF g = NIL THEN g := BoolL(TRUE, line, col) END;
			t := UsesIn(g, nonSys);
			IF t # NIL THEN FailN("Formal.Fair: the guard of a fair step may use only Formal.SystemState and its parameters, not ", t, "", line, col); RETURN END;
			IF pnames.len > 0 THEN g := Subst(g, pnames, pn) END;
			dis := Or(dis, g, line, col)
		END;
		t := UsesIn(lg.goal, nonSys); IF (t = NIL) & (lg.pre # NIL) THEN t := UsesIn(lg.pre, nonSys) END;
		IF t = NIL THEN t := UsesInList(lg.meas, nonSys) END;
		IF t # NIL THEN FailN("Formal.Eventually/Formal.LeadsTo: the goal and the measure may use only Formal.SystemState, not ", t, "", line, col); RETURN END;
		nn := NIL;
		FOR k := 0 TO lg.meas.len - 1 DO
			IF nn = NIL THEN nn := A.NewBinOp(ObvStr.New(">="), lg.meas.Get(k)(A.Expr), IntL(0, line, col), line, col)
			ELSE nn := A.NewBinOp(ObvStr.New("&"), nn, A.NewBinOp(ObvStr.New(">="), lg.meas.Get(k)(A.Expr), IntL(0, line, col), line, col), line, col)
			END
		END;
		enabled := lg.goal;
		IF lg.pre # NIL THEN enabled := Or(enabled, A.NewUnOp(ObvStr.New("~"), lg.pre, line, col), line, col) END;
		enabled := Or(enabled, A.NewBinOp(ObvStr.New("&"), nn, dis, line, col), line, col);
		og := Subst(lg.goal, sysVars, olds); opre := NIL; IF lg.pre # NIL THEN opre := Subst(lg.pre, sysVars, olds) END;
		omeas := A.NewList(); FOR k := 0 TO lg.meas.len - 1 DO omeas.Add(Subst(lg.meas.Get(k)(A.Expr), sysVars, olds)) END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF pd.exported & (steps.Index(pd.name^) >= 0) THEN
				c := NewCtx(pd); ContractClause(c, "ensures", LiveMark(enabled, TRUE), TRUE, line); IF err # NIL THEN RETURN END;
				prog := Lex(lg.meas, omeas, lg.fair.Index(pd.name^) >= 0, line, col);
				IF lg.pre # NIL THEN prog := A.NewBinOp(ObvStr.New("&"), lg.pre, prog, line, col) END;
				prog := Or(Or(og, lg.goal, line, col), prog, line, col);
				IF opre # NIL THEN prog := Or(A.NewUnOp(ObvStr.New("~"), opre, line, col), prog, line, col) END;
				c := NewCtx(pd); ContractClause(c, "ensures", LiveMark(prog, FALSE), TRUE, line); IF err # NIL THEN RETURN END;
				CarryParams(pd)
			END
		END;
		NEW(pd); pd.name := ObvStr.New(""); pd.params := A.NewList(); pd.vars := A.NewList(); pd.consts := A.NewList();
		pd.types := A.NewList(); pd.body := A.NewList(); pd.annotations := A.NewList(); pd.nested := A.NewList();
		c := NewCtx(pd); enabled := Clause(c, enabled, FALSE, FALSE); IF err # NIL THEN RETURN END;
		NEW(pk); pk.cond := enabled; pk.trap := NIL; pk.ghost := TRUE; pk.code := 0; A.SetPos(pk, line, col);
		pk.tag := ObvStr.New("machine: liveness enabled (init)"); m.body.Add(pk)
	END LiveGoal1;

	PROCEDURE Live (m: A.Module);
	(* 16.5: цели Formal.Eventually/Formal.LeadsTo, у каждой своя мера (Formal.Progress, лексикографически по порядку) и
		свои справедливые шаги (Formal.Fair, свидетели параметров Formal.FairAt); переменные — только целые Formal.SystemState *)
		VAR i: INTEGER; olds: A.List; nonSys: A.Names; vd: A.VarDecl; lg: LiveGoal;
	BEGIN
		lg := lives.Get(0)(LiveGoal);
		IF sysVars.len = 0 THEN Fail("Formal.Eventually: no Formal.SystemState in the module", lg.line, lg.col); RETURN END;
		nonSys := A.NewNames(); olds := A.NewList();
		FOR i := 0 TO m.vars.len - 1 DO
			vd := m.vars.Get(i)(A.VarDecl);
			IF sysVars.Index(vd.name^) < 0 THEN nonSys.Add(vd.name)
			ELSIF (TName(vd.type) = NIL) OR (TName(vd.type)^ # "INTEGER") & (TName(vd.type)^ # "LONGINT") THEN
				FailN("Formal.Eventually: the system state variable ", vd.name, " is not an integer (liveness supports integer state only)", lg.line, lg.col); RETURN
			END
		END;
		FOR i := 0 TO sysVars.len - 1 DO olds.Add(OldOf(A.NewIdent(sysVars.Get(i), lg.line, lg.col), lg.line, lg.col)) END;
		FOR i := 0 TO lives.len - 1 DO LiveGoal1(m, lives.Get(i)(LiveGoal), nonSys, olds); IF err # NIL THEN RETURN END END
	END Live;

	PROCEDURE Machines (m: A.Module);
	(* Finish, после политики: контракты Formal.In/To/Msg, проверка рёбер (16.1), двойственность (16.2), шаги (16.3), уточнение (16.4) *)
		VAR i, k, j: INTEGER; p: Pending; mc: Machine; set, t, side: Str; sts: A.Names; e, o: A.Expr; c: Ctx; pd: A.ProcDecl;
			writers: A.Names; changed: BOOLEAN; pk: A.Assert; fields, covered: A.Names; fmc: A.List; r: Carried;
			w, tn: Str; found: BOOLEAN; pa: A.Param; b: ObvStr.Builder;
	BEGIN
		ownMod := m; fields := A.NewNames(); covered := A.NewNames(); fmc := A.NewList();
		FOR i := 0 TO machines.len - 1 DO
			mc := machines.Get(i)(Machine);
			FOR k := 0 TO mc.fields.len - 1 DO IF fields.Index(mc.fields.Get(k)^) < 0 THEN fields.Add(mc.fields.Get(k)); fmc.Add(mc) END END
		END;
		FOR i := 0 TO pending.len - 1 DO
			p := pending.Get(i)(Pending); set := p.set; mc := NIL;
			k := 0; WHILE (set[k] # 0X) & (set[k] # ":") DO INC(k) END;
			IF set[k] = ":" THEN
				t := ObvStr.Sub(set^, 0, k); j := 0; WHILE (t[j] # 0X) & ObvStr.IsSpace(t[j]) DO INC(j) END;
				t := ObvStr.Sub(t^, j, ObvStr.Len(t^) - j); j := ObvStr.Len(t^); WHILE (j > 0) & ObvStr.IsSpace(t[j - 1]) DO DEC(j) END;
				t := ObvStr.Sub(t^, 0, j);
				mc := FindMachine(t);
				IF mc = NIL THEN FailN("Formal.", p.kw, ": no such machine (Formal.States or (*@ machine: *) of an imported stub) before the colon", p.line, p.col); RETURN END;
				set := ObvStr.Sub(set^, k + 1, ObvStr.Len(set^) - k - 1)
			ELSIF (p.e IS A.CallExpr) & (p.e(A.CallExpr).callee IS A.Ident) & (FindMachine(p.e(A.CallExpr).callee(A.Ident).name) # NIL) THEN
				mc := FindMachine(p.e(A.CallExpr).callee(A.Ident).name)
			ELSIF machines.len = 1 THEN mc := machines.Get(0)(Machine)
			ELSIF machines.len = 0 THEN FailN("Formal.", p.kw, ": no state machine (Formal.States) in the module policy", p.line, p.col); RETURN
			ELSE FailN("Formal.", p.kw, ': several machines: name it, Formal.In(e, "M: s1 s2"), or call its abstraction function M(...)', p.line, p.col); RETURN
			END;
			sts := A.NewNames(); j := 0; t := Tok(set, j);
			WHILE t # NIL DO
				IF ~IsWord(t) THEN FailN("Formal.", p.kw, ": expected names separated by spaces", p.line, p.col); RETURN END;
				sts.Add(t); t := Tok(set, j)
			END;
			IF p.e IS A.Field THEN	(* поле состояния: запись без F.To — проверка ребра (16.1) *)
				t := FieldKey(p.c.pr, p.e); k := fields.Index(t^);
				IF k < 0 THEN fields.Add(t); fmc.Add(mc) END;
				IF p.kw^ # "In" THEN covered.Add(Dot(p.c.pr.name, t)) END
			END;
			IF (p.kw^ = "In") OR (p.kw^ = "To") THEN
				FOR j := 0 TO sts.len - 1 DO
					IF mc.states.Index(sts.Get(j)^) < 0 THEN FailN("Formal.In/To: no state ", sts.Get(j), " in the machine", p.line, p.col); RETURN END
				END;
				IF p.kw^ = "In" THEN ContractClause(p.c, "requires", Member(mc, p.e, sts, p.line, p.col), FALSE, p.line)
				ELSE
					ContractClause(p.c, "ensures", Member(mc, p.e, sts, p.line, p.col), TRUE, p.line);
					e := EdgeExpr(mc, OldOf(p.e, p.line, p.col), p.e, "", TRUE, p.line, p.col);
					IF mc.init.len > 0 THEN e := Or(Member(mc, p.e, mc.init, p.line, p.col), e, p.line, p.col) END;	(* начальное — из любого *)
					ContractClause(p.c, "ensures", e, TRUE, p.line)
				END
			ELSE	(* Msg/Send/Recv: один вид сообщения *)
				IF sts.len # 1 THEN FailN("Formal.", p.kw, ': expects one message name: Formal.Send(e, "Req")', p.line, p.col); RETURN END;
				o := NIL; t := sts.Get(0); sts := A.NewNames();
				FOR j := 0 TO mc.from.len - 1 DO
					IF (mc.label.Get(j)^ = t^) & (sts.Index(mc.from.Get(j)^) < 0) THEN sts.Add(mc.from.Get(j)) END
				END;
				IF sts.len = 0 THEN FailN("Formal.Msg/Send/Recv: no transition with the message ", t, " in the machine", p.line, p.col); RETURN END;
				IF (p.kw^ = "Send") & (mc.payK.Index(t^) >= 0) THEN	(* 16.2 + 13.10: груз письма — передача владения *)
					w := mc.payT.Get(mc.payK.Index(t^)); found := FALSE;
					IF ~IsLin(w) THEN FailN("Formal.Protocol: the load type ", w, " of a message is not linear (Formal.Linear)", p.line, p.col); RETURN END;
					FOR j := 0 TO p.c.pr.params.len - 1 DO
						pa := p.c.pr.params.Get(j)(A.Param); tn := TName(pa.type);
						IF (tn # NIL) & (tn^ = w^) & (gives.Index(Dot(p.c.pr.name, pa.name)^) >= 0) THEN found := TRUE END
					END;
					IF ~found THEN
						b := ObvStr.NewBuilder(); b.Add("Formal.Send: the message "); b.AddStr(t); b.Add(" carries "); b.AddStr(w);
						b.Add(" (Formal.Protocol): the procedure must take a parameter of type "); b.AddStr(w); b.Add(" (Formal.Give)");
						Fail(b.Done()^, p.line, p.col); RETURN
					END
				END;
				side := SideOf(p.c.pr, p.e);
				IF (side # NIL) & ((p.kw^ = "Send") OR (p.kw^ = "Recv")) THEN
					k := SideIdx(mc, side);
					IF p.kw^ = "Send" THEN AddWord(mc.sends, k, t) ELSE AddWord(mc.recvs, k, t) END
				END;
				ContractClause(p.c, "requires", Member(mc, p.e, sts, p.line, p.col), FALSE, p.line);
				ContractClause(p.c, "ensures", EdgeExpr(mc, OldOf(p.e, p.line, p.col), p.e, t^, FALSE, p.line, p.col), TRUE, p.line)
			END;
			IF err # NIL THEN RETURN END;
			CarryParams(p.c.pr)
		END;
		IF fields.len > 0 THEN EdgeProcs(m.procs, fields, fmc, covered); IF err # NIL THEN RETURN END END;
		(* машины и стороны диалога — в заглушку (ObvStubGen: (*@ machine: ... *), (*@ machine-side: ... *)) *)
		FOR i := 0 TO machines.len - 1 DO
			mc := machines.Get(i)(Machine);
			IF ~mc.imported THEN
				r := Carry(mc.name, "machine", mc.line); r.ann.Add(A.NewAnnotation(MachineText(mc), mc.line, mc.col))
			END;
			FOR k := 0 TO mc.sides.len - 1 DO
				IF (~Has(mc.sides.Get(k)^, ".")) THEN
					t := Cat3(mc.name^, " ", mc.sides.Get(k)^); t := Cat3(t^, " send", mc.sends.Get(k)^);
					t := Cat3(t^, "recv", mc.recvs.Get(k)^);
					r := Carry(mc.name, "machine-side", mc.line); r.ann.Add(A.NewAnnotation(t, mc.line, mc.col))
				END
			END
		END;
		(* 16.3: состояние системы меняют только шаги *)
		IF (steps.len > 0) & (sysVars.len = 0) THEN Fail("Formal.Step: no Formal.SystemState in the module policy", m.line, m.col); RETURN END;
		IF sysVars.len > 0 THEN
			writers := A.NewNames();
			REPEAT
				changed := FALSE;
				FOR i := 0 TO m.procs.len - 1 DO
					pd := m.procs.Get(i)(A.ProcDecl);
					IF (writers.Index(pd.name^) < 0) & Writes(m, pd.body, writers) THEN writers.Add(pd.name); changed := TRUE END
				END
			UNTIL ~changed;
			FOR i := 0 TO m.procs.len - 1 DO
				pd := m.procs.Get(i)(A.ProcDecl);
				IF pd.exported & (steps.Index(pd.name^) < 0) & (writers.Index(pd.name^) >= 0) THEN
					FailN("Formal.SystemState: exported procedure ", pd.name, " changes the system state but is not a step (Formal.Step)", pd.line, pd.col); RETURN
				END
			END
		END;
		IF sysVars.len > 0 THEN CarrySteps(m); IF err # NIL THEN RETURN END END;
		(* 16.4: каждая экспортная процедура — разрешённый шаг абстрактной машины (метка "machine: refines step P") *)
		IF refines # NIL THEN
			FOR i := 0 TO m.procs.len - 1 DO
				pd := m.procs.Get(i)(A.ProcDecl);
				IF pd.exported THEN
					c := NewCtx(pd); ContractClause(c, "ensures", StepMark(refines), TRUE, refLine); IF err # NIL THEN RETURN END;
					CarryParams(pd)
				END
			END
		END;
		IF refInit # NIL THEN InitCheck(m, refInit, initLine, initCol); IF err # NIL THEN RETURN END END;
		IF refMod # NIL THEN RefinesModule(m); IF err # NIL THEN RETURN END
		ELSIF (rsProc.len > 0) OR (riProc.len > 0) OR (rpProc.len > 0) THEN
			(* RefinesStep/RefinesIf/RefinesPremise — только при абстрактной машине Formal.RefinesModule *)
			IF rsProc.len > 0 THEN e := rsArgs.Get(0)(A.List).Get(0)(A.Expr) ELSIF riProc.len > 0 THEN e := riE.Get(0)(A.Expr) ELSE e := rpE.Get(0)(A.Expr) END;
			Fail("Formal.RefinesStep/RefinesIf/RefinesPremise need an abstract machine: Formal.RefinesModule in the module policy", e.line, e.col); RETURN
		END;
		IF lives.len > 0 THEN Live(m); IF err # NIL THEN RETURN END END;
		IF tellP.len > 0 THEN
			(* 16.2 + 13.10: письмо линейного типа (Formal.Linear) — передача владения: процедура отправки забирает его (Formal.Give) *)
			FOR i := 0 TO tellP.len - 1 DO
				pd := FindProc(m, tellP.Get(i));
				IF pd = NIL THEN FailN("Formal.Tells: no procedure ", tellP.Get(i), " in this module", m.line, m.col); RETURN END;
				IF pd.params.len < 2 THEN FailN("Formal.Tells: the send procedure ", tellP.Get(i), " needs parameters (to, msg, ...)", pd.line, pd.col); RETURN END;
				IF IsLin(TName(pd.params.Get(1)(A.Param).type)) & (gives.Index(Dot(pd.name, pd.params.Get(1)(A.Param).name)^) < 0) THEN
					FailN("Formal.Tells: the message type of ", tellP.Get(i), " is linear (Formal.Linear): the send procedure must take the message (Formal.Give)", pd.line, pd.col); RETURN
				END
			END;
			TellProcs(m.procs); IF err # NIL THEN RETURN END
		END;
		FOR i := 0 TO machines.len - 1 DO Dual(m, machines.Get(i)(Machine)) END
	END Machines;

	PROCEDURE Policy (m: A.Module);
	(* первый блок IF Formal.check в BEGIN модуля — политика владения; блок удаляется из тела *)
		VAR body, rest: A.List; j, i: INTEGER; x: ANYPTR; callee: A.Expr; args: A.List; td: A.TypeDecl; t: A.TypeExpr; ok: BOOLEAN;
			r: Carried; an: A.Annotation; s: ObvStr.Builder; lo, hi: LONGINT; pc: Ctx; e: A.Expr; wr: A.Names; trusted: BOOLEAN;

		PROCEDURE MinvProc (): A.ProcDecl;
			VAR pd: A.ProcDecl;
		BEGIN
			NEW(pd); pd.name := ObvStr.New(""); pd.params := A.NewList(); pd.vars := A.NewList(); pd.consts := A.NewList();
			pd.types := A.NewList(); pd.body := A.NewList(); pd.annotations := A.NewList(); pd.nested := A.NewList();
			RETURN pd
		END MinvProc;

		PROCEDURE ClientVisible (e: A.Expr): BOOLEAN;
		BEGIN
			RETURN Visible(m, e)
		END ClientVisible;

		PROCEDURE CarryVisible (e: A.Expr);
		(* конъюнкты верхнего уровня, видимые клиентам, — каждый отдельной записью "exported invariant" *)
		BEGIN
			IF (e IS A.BinOp) & (e(A.BinOp).op^ = "&") THEN CarryVisible(e(A.BinOp).left); CarryVisible(e(A.BinOp).right)
			ELSIF ClientVisible(e) THEN
				m.annotations.Add(ClauseText("exported invariant", e));	(* Vc: проверка перед любым импортным вызовом *)
				r := Carry(ObvStr.New(""), "exported invariant", x(A.Node).line); r.exprs.Add(e);
				s := ObvStr.NewBuilder(); Text(e, s); r.ann.Add(A.NewAnnotation(s.Done(), x(A.Node).line, x(A.Node).col));
				IF trusted THEN r.params.Add(Arg(args, 1)(A.StrLit).value) END
			END
		END CarryVisible;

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
			IF CallOf(x, callee, args) & (IsF(callee, "States") OR IsF(callee, "Transition") OR IsF(callee, "SystemState")
				OR IsF(callee, "Refines") OR IsF(callee, "RefinesInit") OR IsF(callee, "RefinesModule") OR IsF(callee, "AbsVar") OR IsF(callee, "AbsHidden")
				OR IsF(callee, "StateField") OR IsF(callee, "Tells") OR IsF(callee, "Protocol")
				OR IsF(callee, "Eventually") OR IsF(callee, "Progress") OR IsF(callee, "Fair") OR IsF(callee, "LeadsTo") OR IsF(callee, "FairAt")) THEN
				MachinePolicy(m, callee, args, x(A.Node).line, x(A.Node).col); IF err # NIL THEN RETURN END
			ELSIF CallOf(x, callee, args) & (IsF(callee, "ModuleInv") OR IsF(callee, "ModuleInvTrusted") OR IsF(callee, "SystemInv")) THEN
				(* инвариант модуля (formal-module.md, раздел 17): аннотация модуля (*@ global invariant: P *) — на границе каждой процедуры (Sema/Vc);
					ModuleInvTrusted(cond, "reason") (раздел 18) — (*@ trusted global invariant: P *) и (*@ trusted reason: ... *): тело модуля
					его не доказывает (доверие, печатается в сводке), процедуры сохраняют *)
				trusted := IsF(callee, "ModuleInvTrusted");
				IF ~trusted & (args.len # 1) THEN Fail("Formal.ModuleInv/Formal.SystemInv expect one boolean expression: Formal.ModuleInv(cond)", x(A.Node).line, x(A.Node).col); RETURN END;
				IF trusted & ((args.len # 2) OR ~(Arg(args, 1) IS A.StrLit)) THEN
					Fail('Formal.ModuleInvTrusted expects a boolean expression and a reason string: Formal.ModuleInvTrusted(cond, "reason")', x(A.Node).line, x(A.Node).col); RETURN
				END;
				NEW(pc); pc.pr := MinvProc(); pc.univ := A.NewNames(); pc.ghosts := A.NewNames(); pc.snapNames := A.NewNames();
				pc.snapVals := A.NewList(); pc.used := A.NewNames(); pc.body := A.NewList();
				e := Clause(pc, Arg(args, 0), FALSE, FALSE); IF err # NIL THEN RETURN END;
				IF IsF(callee, "SystemInv") THEN
					IF sysInv = NIL THEN sysInv := e ELSE sysInv := A.NewBinOp(ObvStr.New("&"), sysInv, e, e.line, e.col) END
				END;
				IF pc.used.len > 0 THEN Fail("Formal.ModuleInv: universal variables (Formal.AnyInt) are not allowed in a module invariant; use Formal.Forall", x(A.Node).line, x(A.Node).col); RETURN END;
				IF IsF(callee, "SystemInv") & (sysVars.len > 0) THEN
					(* инвариант системы (16.3) — только над состоянием системы Formal.SystemState *)
					wr := A.NewNames();
					FOR i := 0 TO m.vars.len - 1 DO
						IF sysVars.Index(m.vars.Get(i)(A.VarDecl).name^) < 0 THEN wr.Add(m.vars.Get(i)(A.VarDecl).name) END
					END;
					IF UsesIn(e, wr) # NIL THEN
						FailN("Formal.SystemInv: ", UsesIn(e, wr), " is not in Formal.SystemState", x(A.Node).line, x(A.Node).col); RETURN
					END
				END;
				wr := A.NewNames();
				FOR i := 0 TO m.vars.len - 1 DO
					IF m.vars.Get(i)(A.VarDecl).exported & m.vars.Get(i)(A.VarDecl).writable THEN wr.Add(m.vars.Get(i)(A.VarDecl).name) END
				END;
				IF UsesIn(e, wr) # NIL THEN
					FailN("Formal.ModuleInv: ", UsesIn(e, wr), " is exported writable (x*): other modules may break the invariant; export it read-only (x-)", x(A.Node).line, x(A.Node).col); RETURN
				END;
				IF trusted THEN
					m.annotations.Add(ClauseText("trusted global invariant", e));
					s := ObvStr.NewBuilder(); s.Add("trusted reason: "); s.AddStr(Arg(args, 1)(A.StrLit).value);
					m.annotations.Add(A.NewAnnotation(s.Done(), x(A.Node).line, x(A.Node).col))
				ELSE m.annotations.Add(ClauseText("global invariant", e))
				END;
				(* видимый клиентам (раздел 18): только экспортированные (x-) переменные и константы — заглушка (*@ exported invariant *) *)
				CarryVisible(e)
			ELSIF CallOf(x, callee, args) & IsF(callee, "DefaultModifies") THEN
				(* рамка по умолчанию экспортных процедур без явной Formal.Modifies (раздел 12) *)
				IF (args.len # 1) OR ~(Arg(args, 0) IS A.StrLit) & ~(Arg(args, 0) IS A.CharLit) THEN
					Fail('Formal.DefaultModifies expects a string literal ("g, HEAP" or "")', x(A.Node).line, x(A.Node).col); RETURN
				END;
				IF defMod # NIL THEN Fail("Formal.DefaultModifies: a second default frame in the module policy", x(A.Node).line, x(A.Node).col); RETURN END;
				defMod := StrArg(0); defModLine := x(A.Node).line; defModCol := x(A.Node).col
			ELSIF CallOf(x, callee, args) & IsF(callee, "GhostField") THEN
				(* призрачное поле (TCB.md, владение объектов): Formal.GhostField("T", "f", "l1, l2", "r1") — поле f записи типа T
					(указатель на запись этого модуля) объявлено в записи для компилятора, но верификатору оно призрачное:
					из записи удаляется, вместо него — (*@ ghost field T.f: O links: l1, l2 roots: r1 *) (O — тип поля);
					код его не читает и не пишет (ObvSema), меняется оно только автоматически (связи и корни) *)
				IF (args.len # 4) OR (StrArg(0) = NIL) OR (StrArg(1) = NIL) OR (StrArg(2) = NIL) OR (StrArg(3) = NIL) THEN
					Fail('Formal.GhostField expects four strings: Formal.GhostField("T", "field", "link1, link2", "root1, root2")', x(A.Node).line, x(A.Node).col); RETURN
				END;
				td := Type(StrArg(0)); t := NIL;
				IF (td # NIL) & (td.type IS A.PointerType) THEN
					t := td.type(A.PointerType).target;
					WHILE (t # NIL) & (t IS A.NamedType) & (Type(t(A.NamedType).name) # NIL) DO t := Type(t(A.NamedType).name).type END
				END;
				IF (t = NIL) OR ~(t IS A.RecordType) THEN
					FailN("Formal.GhostField: ", StrArg(0), " is not a pointer-to-record type of this module", x(A.Node).line, x(A.Node).col); RETURN
				END;
				ok := FALSE; rest := A.NewList();
				FOR i := 0 TO t(A.RecordType).fields.len - 1 DO
					IF t(A.RecordType).fields.Get(i)(A.FieldDecl).name^ = StrArg(1)^ THEN
						ok := TRUE; s := ObvStr.NewBuilder(); s.Add("ghost field "); s.AddStr(StrArg(0)); s.Char("."); s.AddStr(StrArg(1)); s.Add(": ");
						TypeText(t(A.RecordType).fields.Get(i)(A.FieldDecl).type, s)
					ELSE rest.Add(t(A.RecordType).fields.Get(i))
					END
				END;
				IF ~ok THEN FailN("Formal.GhostField: no field ", StrArg(1), " in the record of the type", x(A.Node).line, x(A.Node).col); RETURN END;
				t(A.RecordType).fields := rest;
				s.Add(" links: "); s.AddStr(StrArg(2)); s.Add(" roots: "); s.AddStr(StrArg(3));
				m.annotations.Add(A.NewAnnotation(s.Done(), x(A.Node).line, x(A.Node).col))
			ELSIF ~CallOf(x, callee, args) OR ~(IsF(callee, "Linear") & (args.len = 1) OR IsF(callee, "Owner") & (args.len = 2)
				OR IsF(callee, "Range") & (args.len = 3))
				OR (StrArg(0) = NIL) OR (args.len = 2) & (StrArg(1) = NIL) THEN
				Fail('Formal: the module policy block admits only Formal.Linear("T"), Formal.Owner("R", "field"), Formal.Range("T", lo, hi), Formal.ModuleInv(cond), Formal.ModuleInvTrusted(cond, "reason"), Formal.DefaultModifies("frame"), Formal.GhostField("T", "f", "links", "roots"), Formal.States, Formal.Transition, Formal.SystemState, Formal.SystemInv, Formal.Refines and Formal.RefinesInit', x(A.Node).line, x(A.Node).col);
				RETURN
			ELSE
			td := Type(StrArg(0));
			IF td = NIL THEN FailN("Formal: module policy: no type ", StrArg(0), " in this module", x(A.Node).line, x(A.Node).col); RETURN END;
			IF IsF(callee, "Range") THEN
				(* диапазон (13.11): синоним целого типа, границы — константные выражения *)
				t := td.type;
				WHILE (t # NIL) & (t IS A.NamedType) & (Type(t(A.NamedType).name) # NIL) DO t := Type(t(A.NamedType).name).type END;
				IF ~((t # NIL) & (t IS A.NamedType) & ((t(A.NamedType).name^ = "INTEGER") OR (t(A.NamedType).name^ = "SHORTINT")
					OR (t(A.NamedType).name^ = "LONGINT") OR (t(A.NamedType).name^ = "BYTE"))) THEN
					FailN("Formal.Range: ", StrArg(0), " is not a synonym of an integer type", x(A.Node).line, x(A.Node).col); RETURN
				END;
				IF ~ConstVal(m, Arg(args, 1), lo, 0) OR ~ConstVal(m, Arg(args, 2), hi, 0) THEN
					Fail("Formal.Range: the bounds must be constant integer expressions", x(A.Node).line, x(A.Node).col); RETURN
				END;
				IF lo > hi THEN FailN("Formal.Range: empty range for ", StrArg(0), "", x(A.Node).line, x(A.Node).col); RETURN END;
				IF rngT.Index(StrArg(0)^) >= 0 THEN FailN("Formal.Range: a second range for ", StrArg(0), "", x(A.Node).line, x(A.Node).col); RETURN END;
				IF ~AddRange(StrArg(0), lo, hi) THEN Fail("Formal.Range: too many ranges", x(A.Node).line, x(A.Node).col); RETURN END;
				r := Carry(ObvStr.New(""), "range", x(A.Node).line);
				s := ObvStr.NewBuilder(); s.AddStr(StrArg(0)); s.Char(" "); s.Int(lo); s.Char(" "); s.Int(hi)
			ELSIF IsF(callee, "Linear") THEN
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
			END
		END;
		rest := A.NewList(); FOR j := 1 TO m.body.len - 1 DO rest.Add(m.body.Get(j)) END;
		m.body := rest
	END Policy;

	PROCEDURE RangeAnn (a, t: Str);
	(* "T lo hi" из (*@ range: ... *) заглушки модуля с псевдонимом a: диапазон типа a.T *)
		VAR i, n, w: INTEGER; name: Str; v: ARRAY 2 OF LONGINT; neg, ok: BOOLEAN;
	BEGIN
		n := ObvStr.Len(t^); i := 0;
		WHILE (i < n) & ObvStr.IsSpace(t[i]) DO INC(i) END;
		w := i; WHILE (i < n) & ~ObvStr.IsSpace(t[i]) DO INC(i) END;
		IF i = w THEN RETURN END;
		name := ObvStr.Sub(t^, w, i - w); ok := TRUE;
		FOR w := 0 TO 1 DO
			WHILE (i < n) & ObvStr.IsSpace(t[i]) DO INC(i) END;
			neg := (i < n) & (t[i] = "-"); IF neg THEN INC(i) END;
			IF ~((i < n) & (t[i] >= "0") & (t[i] <= "9")) THEN ok := FALSE END;
			v[w] := 0; WHILE (i < n) & (t[i] >= "0") & (t[i] <= "9") DO v[w] := v[w] * 10 + ORD(t[i]) - ORD("0"); INC(i) END;
			IF neg THEN v[w] := -v[w] END
		END;
		IF ok & (rngT.Index(Dot(a, name)^) < 0) THEN ok := AddRange(Dot(a, name), v[0], v[1]) END
	END RangeAnn;

	PROCEDURE MachineAnn (a, t: Str);
	(* (*@ machine: Chan idle=0 wait=1 | -> idle; idle -> wait : Req; ... *) заглушки модуля с псевдонимом a: машина a.Chan *)
		VAR i: INTEGER; w, st: Str; mc: Machine; v: LONGINT; neg: BOOLEAN; k: INTEGER;
	BEGIN
		i := 0; w := Tok(t, i); IF ~IsWord(w) OR (FindMachine(Dot(a, w)) # NIL) THEN RETURN END;
		mc := NewMachine(Dot(a, w), 0, 0); mc.imported := TRUE;
		LOOP
			st := Tok(t, i); IF (st = NIL) OR (st^ = "|") THEN EXIT END;
			w := Tok(t, i); IF (w = NIL) OR (w^ # "=") THEN RETURN END;
			w := Tok(t, i); neg := (w # NIL) & (w^ = "-"); IF neg THEN w := Tok(t, i) END;
			IF (w = NIL) OR ~((w[0] >= "0") & (w[0] <= "9")) OR (mc.states.len >= LEN(mc.vals)) THEN RETURN END;
			v := 0; k := 0; WHILE (w[k] >= "0") & (w[k] <= "9") DO v := v * 10 + ORD(w[k]) - ORD("0"); INC(k) END;
			IF neg THEN v := -v END;
			mc.vals[mc.states.len] := v; mc.states.Add(st)
		END;
		IF st = NIL THEN RETURN END;
		ParseTransitions(mc, ObvStr.Sub(t^, i, ObvStr.Len(t^) - i), 0, 0);
		machines.Add(mc)
	END MachineAnn;

	PROCEDURE MachineSideAnn (a, t: Str);
	(* (*@ machine-side: Chan Server send Resp recv Req *): сторона a.Server машины a.Chan (двойственность, 16.2) *)
		VAR i, k, which: INTEGER; w: Str; mc: Machine;
	BEGIN
		i := 0; w := Tok(t, i); IF ~IsWord(w) THEN RETURN END;
		mc := FindMachine(Dot(a, w)); IF mc = NIL THEN RETURN END;
		w := Tok(t, i); IF ~IsWord(w) THEN RETURN END;
		k := SideIdx(mc, Dot(a, w)); which := 0;
		w := Tok(t, i);
		WHILE w # NIL DO
			IF w^ = "send" THEN which := 1 ELSIF w^ = "recv" THEN which := 2
			ELSIF which = 1 THEN AddWord(mc.sends, k, w) ELSIF which = 2 THEN AddWord(mc.recvs, k, w)
			END;
			w := Tok(t, i)
		END
	END MachineSideAnn;

	PROCEDURE ScanPolicy (a, text: Str);
	(* (*@ ownership: linear T | takes P.x #i | shared P.x #i | borrows P.x #i | gives F | owner R.f *) в тексте .def модуля с псевдонимом a *)
		VAR i, j, n, e, k, v: INTEGER; c, w, arg: Str; sh: BOOLEAN;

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
				IF At(k, "machine:") THEN	(* машина состояний заглушки (16.1/16.2, state-machines.md) *)
					INC(k, 8); MachineAnn(a, ObvStr.Sub(text^, k, j - k))
				ELSIF At(k, "machine-side:") THEN
					INC(k, 13); MachineSideAnn(a, ObvStr.Sub(text^, k, j - k))
				ELSIF At(k, "range:") THEN	(* (*@ range: T lo hi *) — диапазон (13.11) *)
					INC(k, 6); RangeAnn(a, ObvStr.Sub(text^, k, j - k))
				ELSIF At(k, "range-struct:") THEN	(* (*@ range-struct: R [nozero] *) — структурный тип с диапазонной компонентой *)
					INC(k, 13); WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
					e := k; WHILE (e < j) & ~ObvStr.IsSpace(text[e]) DO INC(e) END;
					IF (e > k) & (rngS.Index(Dot(a, ObvStr.Sub(text^, k, e - k))^) < 0) THEN
						rngS.Add(Dot(a, ObvStr.Sub(text^, k, e - k)));
						k := e; WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
						IF At(k, "nozero") THEN rngSNZ.Add(ObvStr.New("1")) ELSE rngSNZ.Add(ObvStr.New("0")) END
					END
				ELSIF At(k, "range-field:") THEN	(* (*@ range-field: T.f D *) / (*@ range-field: T[] D *) — компонента импортного типа *)
					INC(k, 12); WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
					e := k; WHILE (e < j) & ~ObvStr.IsSpace(text[e]) DO INC(e) END;
					w := Dot(a, ObvStr.Sub(text^, k, e - k));
					k := e; WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
					e := k; WHILE (e < j) & ~ObvStr.IsSpace(text[e]) DO INC(e) END;
					IF (e > k) & (rngFK.Index(w^) < 0) THEN rngFK.Add(w); rngFT.Add(Dot(a, ObvStr.Sub(text^, k, e - k))) END
				ELSIF At(k, "ownership:") THEN
					IF ownAware.Index(a^) < 0 THEN ownAware.Add(a) END;
					INC(k, 10); WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
					e := k; WHILE (e < j) & ~ObvStr.IsSpace(text[e]) DO INC(e) END;
					w := ObvStr.Sub(text^, k, e - k);
					k := e; WHILE (k < j) & ObvStr.IsSpace(text[k]) DO INC(k) END;
					e := k; WHILE (e < j) & ~ObvStr.IsSpace(text[e]) DO INC(e) END;
					arg := ObvStr.Sub(text^, k, e - k);
					IF (w^ = "linear") & (arg^ # "") THEN linTypes.Add(Dot(a, arg))
					ELSIF (w^ = "gives") & (arg^ # "") THEN impGives.Add(Dot(a, arg))
					ELSIF (w^ = "takes") OR (w^ = "shared") THEN
						sh := w^ = "shared";
						(* arg = P.x; затем #i *)
						v := 0; WHILE (arg[v] # 0X) & (arg[v] # ".") DO INC(v) END;
						c := ObvStr.Sub(arg^, 0, v);
						k := e; WHILE (k < j) & (text[k] # "#") DO INC(k) END;
						IF k < j THEN
							INC(k); v := 0; WHILE (k < j) & (text[k] >= "0") & (text[k] <= "9") DO v := v * 10 + ORD(text[k]) - ORD("0"); INC(k) END;
							w := Dot(a, c); arg := SufK(w, "#", v);
							IF sh THEN impShared.Add(arg) ELSE impTakes.Add(arg) END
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
		(* займы: параметр-значение линейного типа, который не забирается — "borrows P.x #i" (исключительный) или
			"shared P.x #i" (Formal.Shared): клиент знает, что модуль осведомлён о владении *)
		FOR k := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(k)(A.ProcDecl);
			FOR i := 0 TO pd.params.len - 1 DO
				n := pd.params.Get(i)(A.Param).name;
				IF ~pd.params.Get(i)(A.Param).byVar & ~pd.params.Get(i)(A.Param).inMode & IsLin(TName(pd.params.Get(i)(A.Param).type))
					& ~HasDot(TName(pd.params.Get(i)(A.Param).type)) & (takes.Index(Dot(pd.name, n)^) < 0) THEN
					IF shared.Index(Dot(pd.name, n)^) >= 0 THEN r := Carry(ObvStr.New(""), "shared", 0)
					ELSE r := Carry(ObvStr.New(""), "borrows", 0)
					END;
					s := ObvStr.NewBuilder(); s.AddStr(Dot(pd.name, n)); s.Add(" #"); s.Int(i); r.params.Add(s.Done())
				END
			END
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

	PROCEDURE DefaultModifies (m: A.Module);
	(* Formal.DefaultModifies("..."): (*@ modifies: ... *) каждой экспортной процедуре модуля (не методу) без явной рамки;
		проверяется против вычисленной рамки как явная, stubgen переносит её в заглушку *)
		VAR i, k, j: INTEGER; pd: A.ProcDecl; has: BOOLEAN; c: Str; b: ObvStr.Builder; an: A.Annotation; r: Carried; tn: Str;

		PROCEDURE Starts (s: Str; p: INTEGER; IN pre: ARRAY OF CHAR): BOOLEAN;
			VAR q: INTEGER;
		BEGIN
			q := 0; WHILE (pre[q] # 0X) & (p + q < LEN(s^)) & (s[p + q] = pre[q]) DO INC(q) END;
			RETURN pre[q] = 0X
		END Starts;

	BEGIN
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF pd.exported & ~pd.dynSpec & ~pd.headingOnly & ~pd.isCode THEN
				has := FALSE;
				FOR k := 0 TO pd.annotations.len - 1 DO
					c := pd.annotations.Get(k)(A.Annotation).content; j := 0; WHILE ObvStr.IsSpace(c[j]) DO INC(j) END;
					IF Starts(c, j, "modifies:") THEN has := TRUE END
				END;
				(* метод T_M: первый параметр — приёмник типа T *)
				IF (pd.params.len > 0) & (pd.params.Get(0)(A.Param).type IS A.NamedType) THEN
					tn := pd.params.Get(0)(A.Param).type(A.NamedType).name;
					b := ObvStr.NewBuilder(); b.AddStr(tn); b.Char("_");
					IF Starts(pd.name, 0, b.Done()^) THEN has := TRUE END
				END;
				IF ~has THEN
					b := ObvStr.NewBuilder(); b.Add("modifies: "); b.AddStr(defMod);
					an := A.NewAnnotation(b.Done(), defModLine, defModCol); pd.annotations.Add(an);
					r := Carry(pd.name, "modifies", defModLine); r.ann.Add(an); r.kw := ObvStr.New("modifies default")
				END
			END
		END
	END DefaultModifies;

	PROCEDURE O7Client* (m: A.Module);
	(** модуль o7 без IMPORT Formal (13.11): диапазоны импортных модулей — (*@ range: T lo hi *), range-struct,
		range-field их заглушек .def в каталогах --stubs — применяются так же, как у клиента CP *)
	BEGIN
		IF err # NIL THEN RETURN END;
		alias := NIL;
		ImportPolicies(m);
		IF (err = NIL) & (rngT.len > 0) THEN Ranges(m) END
	END O7Client;

	PROCEDURE Finish* (m: A.Module);
	(** конец модуля: процедуры-спецификации и леммы — аннотации первой оставшейся процедуры; импорт Formal снят *)
		VAR keep: A.List; i, k: INTEGER; pd: A.ProcDecl; imps: A.Names; s: ObvStr.Builder;
	BEGIN
		IF (alias = NIL) & (m.importAliases # NIL) & (m.importReals # NIL) THEN SetImports(m.importAliases, m.importReals) END;
		IF err # NIL THEN RETURN END;
		IF alias = NIL THEN	(* клиент без Formal: политика владения импортных модулей (13.10) *)
			ImportPolicies(m); IF linTypes.len > 0 THEN Own(m) END;
			IF (err = NIL) & (rngT.len > 0) THEN Ranges(m) END;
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
		Machines(m); IF err # NIL THEN RETURN END;
		IF defMod # NIL THEN DefaultModifies(m) END;
		IF (linTypes.len > 0) OR (gives.len > 0) THEN Own(m); IF err # NIL THEN RETURN END END;
		IF (rngT.len > 0) OR rngIn THEN Ranges(m); IF err # NIL THEN RETURN END END;
		m.annotations.AddAll(objInvs);
		FOR i := 0 TO tinvT.len - 1 DO
			pd := NIL;
			FOR k := 0 TO m.types.len - 1 DO
				IF m.types.Get(k)(A.TypeDecl).name^ = tinvT.Get(i)^ THEN
					s := ObvStr.NewBuilder(); s.Add("invariant: "); s.AddStr(tinvP.Get(i));
					m.types.Get(k)(A.TypeDecl).annotations.Add(A.NewAnnotation(s.Done(), m.types.Get(k)(A.TypeDecl).line, m.types.Get(k)(A.TypeDecl).col));
					pd := m.procs.Get(0)(A.ProcDecl)
				END
			END;
			IF pd = NIL THEN FailN("Formal.TypeInv: no record type ", tinvT.Get(i), " in this module", m.line, m.col); RETURN END
		END;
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
