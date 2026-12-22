MODULE Obv_devVc;
(** Тесты ObvSmt и ObvVc (M4, M5): термы, объявления, запрос, генерация, define-fun-rec. *)

	IMPORT UnitAssert, ObvStr, ObvAst, ObvSmt, ObvCli;

	PROCEDURE TestTerms*;
		VAR n: ObvAst.Names; x: LONGINT;
	BEGIN
		UnitAssert.True(ObvSmt.Int(5)^ = "5", "smt_int 5");
		UnitAssert.True(ObvSmt.Int(-7)^ = "(- 7)", "smt_int -7");
		n := ObvAst.NewNames();
		UnitAssert.True(ObvSmt.And(n)^ = "true", "and []");
		n.Add(ObvStr.New("a"));
		UnitAssert.True(ObvSmt.Or(n)^ = "a", "or [a]");
		n.Add(ObvStr.New("b"));
		UnitAssert.True(ObvSmt.And(n)^ = "(and a b)", "and [a b]");
		UnitAssert.True(ObvSmt.LiteralInt(ObvStr.New(" (- 12) "), x) & (x = -12), "literal (- 12)");
		UnitAssert.True(ObvSmt.LiteralInt(ObvStr.New("-3"), x) & (x = -3), "literal -3");
		UnitAssert.True(~ObvSmt.LiteralInt(ObvStr.New("(+ 1 2)"), x), "не литерал")
	END TestTerms;

	PROCEDURE TestDeclare*;
		VAR b: ObvSmt.SmtBuilder; n: ObvAst.Names; q: ObvStr.Str;
	BEGIN
		b := ObvSmt.NewBuilder();
		UnitAssert.True(b.Declare("P_x", "Int")^ = "v_P_x", "имя");
		UnitAssert.True(b.Declare("P_x", "Int")^ = "v_P_x_1", "коллизия");
		UnitAssert.True(b.Declare("__a..b__", "Bool")^ = "v_a_b", "санитизация");
		UnitAssert.True(b.Declare("", "Int")^ = "v_v", "пустое");
		n := ObvAst.NewNames(); n.Add(ObvStr.New("(> v_P_x 0)")); n.Add(ObvStr.New("true"));
		q := b.Query(n, ObvStr.New("v_a_b"), 0);
		UnitAssert.True(q^ = "(set-logic ALL)" + 0AX + "(set-option :produce-models true)" + 0AX
			+ "(declare-const v_P_x Int)" + 0AX + "(declare-const v_a_b Bool)" + 0AX
			+ "(assert (> v_P_x 0))" + 0AX + "(assert (not v_a_b))" + 0AX + "(check-sat)" + 0AX, "build_query")
	END TestDeclare;

	PROCEDURE TestVerifySmt*;
		VAR out: ObvStr.Builder; st: INTEGER; src: ObvStr.Str;
	BEGIN
		src := ObvStr.New("MODULE M; PROCEDURE F*(x: INTEGER): INTEGER; (*@ ensures: result = x *) BEGIN RETURN x END F; END M.");
		out := ObvStr.NewBuilder();
		st := ObvCli.VerifySource(src, "m.obn", FALSE, TRUE, FALSE, ObvAst.NewNames(), ObvAst.NewNames(), out);
		UnitAssert.EqualInt(0, st, "статус");
		UnitAssert.True(out.Done()^ = ";; F 1:8 postcondition #1" + 0AX + "(set-logic ALL)" + 0AX
			+ "(set-option :produce-models true)" + 0AX + "(declare-const v_F_x Int)" + 0AX
			+ "(assert (not (= v_F_x v_F_x)))" + 0AX + "(check-sat)" + 0AX, "запрос")
	END TestVerifySmt;

	PROCEDURE TestFunDefs*;
	(* M5 (ADR 0006): define-fun-rec по used_functions (зависимости первыми) и запрос с одной развёрткой *)
		VAR b: ObvSmt.SmtBuilder; fn, fs, n: ObvAst.Names; q: ObvStr.Str; nl: ARRAY 2 OF CHAR;
	BEGIN
		nl[0] := 0AX; nl[1] := 0X;
		b := ObvSmt.NewBuilder();
		UnitAssert.True(b.Declare("x", "Int")^ = "v_x", "имя");
		fn := ObvAst.NewNames(); fn.Add(ObvStr.New("h_G_v_i")); fs := ObvAst.NewNames(); fs.Add(ObvStr.New("Int"));
		b.SetFun("h_G_loop", fn, fs, ObvStr.New("Int"), ObvStr.New("(ite (< h_G_v_i 0) (h_G_loop (+ h_G_v_i 1)) h_G_v_i)"));
		b.SetFun("h_F_loop", fn, fs, ObvStr.New("Int"), ObvStr.New("(h_G_loop h_G_v_i)"));
		n := ObvAst.NewNames(); n.Add(ObvStr.New("(> v_x 0)"));
		q := b.Query(n, ObvStr.New("(= (h_F_loop v_x) v_x)"), 0);
		UnitAssert.True(q^ = "(set-logic ALL)" + nl + "(set-option :produce-models true)" + nl
			+ "(declare-const v_x Int)" + nl
			+ "(define-fun-rec h_G_loop ((h_G_v_i Int)) Int (ite (< h_G_v_i 0) (h_G_loop (+ h_G_v_i 1)) h_G_v_i))" + nl
			+ "(define-fun-rec h_F_loop ((h_G_v_i Int)) Int (h_G_loop h_G_v_i))" + nl
			+ "(assert (> v_x 0))" + nl + "(assert (not (= (h_F_loop v_x) v_x)))" + nl + "(check-sat)" + nl, "build_query");
		q := b.UnfoldOnceQuery(n, ObvStr.New("(= (h_F_loop (+ v_x 1)) v_x)"), 2000);
		UnitAssert.True(q^ = "(set-logic ALL)" + nl + "(set-option :produce-models true)" + nl
			+ "(set-option :timeout 2000)" + nl + "(declare-const v_x Int)" + nl
			+ "(declare-fun h_G_loop (Int) Int)" + nl + "(declare-fun h_F_loop (Int) Int)" + nl
			+ "(assert (= (h_F_loop (+ v_x 1)) (let ((h_G_v_i (+ v_x 1))) (h_G_loop h_G_v_i))))" + nl
			+ "(assert (> v_x 0))" + nl + "(assert (not (= (h_F_loop (+ v_x 1)) v_x)))" + nl + "(check-sat)" + nl, "unfold_once");
		UnitAssert.True(b.UnfoldOnceQuery(n, ObvStr.New("(forall ((q_1 Int)) (= (h_F_loop q_1) 0))"), 2000) = NIL, "квантор");
		UnitAssert.True(b.UnfoldOnceQuery(n, ObvStr.New("(= v_x 1)"), 2000) = NIL, "нет функций")
	END TestFunDefs;

END Obv_devVc.
