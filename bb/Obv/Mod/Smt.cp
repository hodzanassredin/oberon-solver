MODULE ObvSmt;
(** Построитель SMT-LIB (smt.py, M4): термы — строки, объявления констант
	с санитизацией имён (SMTBuilder.declare), выбор используемых имён по
	словам текста (used_names) и сборка запроса build_query (без
	reach-преамбулы, define-fun-rec и --bitvec — их нет в подмножестве M4).
	Решатель — постоянный сеанс z3 -in через ObvProc, как Z3Session:
	(reset), скрипт, (echo маркер); по сроку процесс убивается, ответ unknown. *)

	IMPORT ObvStr, ObvMap, ObvBuf, ObvProc, A := ObvAst;

	CONST
		proved* = 0; failed* = 1; unknown* = 2;
		sentinel = "@@oberon-verifier-end@@";

	TYPE
		Str* = ObvStr.Str;
		Builder = ObvStr.Builder;

		Box = POINTER TO RECORD s: Str END;

		SmtBuilder* = POINTER TO RECORD
			decls-: ObvMap.Map;	(** имя -> сорт (Box) в порядке объявления *)
			counter: INTEGER
		END;

		Solver* = POINTER TO RECORD
			path: ARRAY 1024 OF CHAR;
			p: ObvProc.Process;
			timeoutMs*: INTEGER
		END;

	(* --- термы ---------------------------------------------------------- *)

	PROCEDURE Int* (x: LONGINT): Str;
	(** smt_int *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		IF x >= 0 THEN b.Int(x) ELSE b.Add("(- "); b.Int(-x); b.Char(")") END;
		RETURN b.Done()
	END Int;

	PROCEDURE Bool* (x: BOOLEAN): Str;
	BEGIN
		IF x THEN RETURN ObvStr.New("true") END;
		RETURN ObvStr.New("false")
	END Bool;

	PROCEDURE Join (IN op, empty: ARRAY OF CHAR; terms: A.Names): Str;
		VAR b: Builder; i: INTEGER;
	BEGIN
		IF terms.len = 0 THEN RETURN ObvStr.New(empty) END;
		IF terms.len = 1 THEN RETURN terms.Get(0) END;
		b := ObvStr.NewBuilder(); b.Char("("); b.Add(op);
		FOR i := 0 TO terms.len - 1 DO b.Char(" "); b.AddStr(terms.Get(i)) END;
		b.Char(")");
		RETURN b.Done()
	END Join;

	PROCEDURE And* (terms: A.Names): Str;
	BEGIN
		RETURN Join("and", "true", terms)
	END And;

	PROCEDURE Or* (terms: A.Names): Str;
	BEGIN
		RETURN Join("or", "false", terms)
	END Or;

	PROCEDURE And2* (a, b: Str): Str;
		VAR n: A.Names;
	BEGIN
		n := A.NewNames(); n.Add(a); n.Add(b);
		RETURN And(n)
	END And2;

	PROCEDURE Or2* (a, b: Str): Str;
		VAR n: A.Names;
	BEGIN
		n := A.NewNames(); n.Add(a); n.Add(b);
		RETURN Or(n)
	END Or2;

	PROCEDURE Not* (t: Str): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("(not "); b.AddStr(t); b.Char(")");
		RETURN b.Done()
	END Not;

	PROCEDURE App* (IN op: ARRAY OF CHAR; a, c: Str): Str;
	(** (op a c) *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Char("("); b.Add(op); b.Char(" "); b.AddStr(a); b.Char(" "); b.AddStr(c); b.Char(")");
		RETURN b.Done()
	END App;

	PROCEDURE LiteralInt* (t: Str; OUT x: LONGINT): BOOLEAN;
	(** literal_int: "-?\d+" или "(- \d+)" (после strip) *)
		VAR i, n, j: INTEGER; neg, paren: BOOLEAN; s: Str;
	BEGIN
		x := 0; i := 0; n := ObvStr.Len(t^);
		WHILE (i < n) & ObvStr.IsSpace(t[i]) DO INC(i) END;
		WHILE (n > i) & ObvStr.IsSpace(t[n - 1]) DO DEC(n) END;
		s := ObvStr.Sub(t^, i, n - i); n := n - i; i := 0;
		neg := FALSE; paren := FALSE;
		IF (n >= 4) & (s[0] = "(") & (s[1] = "-") & (s[2] = " ") & (s[n - 1] = ")") THEN
			paren := TRUE; neg := TRUE; i := 3; DEC(n)
		ELSIF (n >= 1) & (s[0] = "-") THEN neg := TRUE; i := 1
		END;
		IF i >= n THEN RETURN FALSE END;
		FOR j := i TO n - 1 DO
			IF (s[j] < "0") OR (s[j] > "9") THEN RETURN FALSE END;
			IF x > 100000000000000000 THEN RETURN FALSE END;
			x := x * 10 + (ORD(s[j]) - ORD("0"))
		END;
		IF neg THEN x := -x END;
		RETURN TRUE
	END LiteralInt;

	(* --- построитель ---------------------------------------------------- *)

	PROCEDURE IsWord* (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "a") & (ch <= "z") OR (ch >= "A") & (ch <= "Z") OR (ch >= "0") & (ch <= "9") OR (ch = "_")
	END IsWord;

	PROCEDURE NewBuilder* (): SmtBuilder;
		VAR b: SmtBuilder;
	BEGIN
		NEW(b); b.decls := ObvMap.New(); b.counter := 0;
		RETURN b
	END NewBuilder;

	PROCEDURE Sanitize (IN hint: ARRAY OF CHAR): Str;
	(* "v_" + re.sub("_+", "_", re.sub("[^A-Za-z0-9_]", "_", hint)).strip("_") или "v_v" *)
		VAR b: Builder; i: INTEGER; ch: CHAR; t: Str; lo, hi: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); i := 0;
		WHILE (i < LEN(hint)) & (hint[i] # 0X) DO
			ch := hint[i]; IF ~IsWord(ch) THEN ch := "_" END;
			IF (ch # "_") OR (b.len = 0) OR (b.Done()[b.len - 1] # "_") THEN b.Char(ch) END;
			INC(i)
		END;
		t := b.Done(); lo := 0; hi := b.len;
		WHILE (lo < hi) & (t[lo] = "_") DO INC(lo) END;
		WHILE (hi > lo) & (t[hi - 1] = "_") DO DEC(hi) END;
		b := ObvStr.NewBuilder(); b.Add("v_");
		IF hi = lo THEN b.Char("v") ELSE b.Add(ObvStr.Sub(t^, lo, hi - lo)^) END;
		RETURN b.Done()
	END Sanitize;

	PROCEDURE (b: SmtBuilder) Declare* (IN hint, sort: ARRAY OF CHAR): Str, NEW;
		VAR base, name: Str; s: Builder; box: Box;
	BEGIN
		base := Sanitize(hint); name := base;
		WHILE b.decls.Has(name^) DO
			INC(b.counter);
			s := ObvStr.NewBuilder(); s.AddStr(base); s.Char("_"); s.Int(b.counter); name := s.Done()
		END;
		NEW(box); box.s := ObvStr.New(sort); b.decls.Put(name^, box);
		RETURN name
	END Declare;

	PROCEDURE Words* (IN text: ARRAY OF CHAR; out: ObvMap.Map);
	(** word_tokens: максимальные отрезки [A-Za-z0-9_] *)
		VAR i, j: INTEGER;
	BEGIN
		i := 0;
		WHILE (i < LEN(text)) & (text[i] # 0X) DO
			IF IsWord(text[i]) THEN
				j := i; WHILE IsWord(text[j]) DO INC(j) END;
				out.Put(ObvStr.Sub(text, i, j - i)^, NIL); i := j
			ELSE INC(i)
			END
		END
	END Words;

	PROCEDURE SortNames* (n: A.Names);
		VAR i, j: INTEGER; x: Str;
	BEGIN
		FOR i := 1 TO n.len - 1 DO
			x := n.Get(i); j := i;
			WHILE (j > 0) & (n.Get(j - 1)^ > x^) DO n.Set(j, n.Get(j - 1)); DEC(j) END;
			n.Set(j, x)
		END
	END SortNames;

	PROCEDURE (b: SmtBuilder) UsedNames* (IN text: ARRAY OF CHAR): A.Names, NEW;
		VAR words: ObvMap.Map; i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; out: A.Names;
	BEGIN
		words := ObvMap.New(); Words(text, words); out := A.NewNames();
		FOR i := 0 TO b.decls.Slots() - 1 DO
			IF b.decls.At(i, k, v, x) & words.Has(k^) THEN out.Add(ObvStr.New(k^)) END
		END;
		SortNames(out);
		RETURN out
	END UsedNames;

	PROCEDURE (b: SmtBuilder) Query* (assumptions: A.Names; goal: Str; timeoutMs: INTEGER): Str, NEW;
	(** build_query(assumptions, goal, timeout) *)
		VAR comb, used: A.Names; i: INTEGER; s, all: Builder; a: Str; v: ANYPTR;
	BEGIN
		comb := A.NewNames();
		FOR i := 0 TO assumptions.len - 1 DO
			a := assumptions.Get(i); IF a^ # "true" THEN comb.Add(a) END
		END;
		all := ObvStr.NewBuilder(); all.AddStr(And(comb)); all.Char(" "); all.AddStr(goal);
		used := b.UsedNames(all.Done()^);
		s := ObvStr.NewBuilder();
		s.Add("(set-logic ALL)"); s.Char(0AX); s.Add("(set-option :produce-models true)"); s.Char(0AX);
		IF timeoutMs > 0 THEN s.Add("(set-option :timeout "); s.Int(timeoutMs); s.Char(")"); s.Char(0AX) END;
		FOR i := 0 TO used.len - 1 DO
			v := b.decls.Get(used.Get(i)^);
			s.Add("(declare-const "); s.AddStr(used.Get(i)); s.Char(" "); s.AddStr(v(Box).s); s.Char(")"); s.Char(0AX)
		END;
		IF comb.len = 1 THEN s.Add("(assert "); s.AddStr(comb.Get(0)); s.Char(")"); s.Char(0AX)
		ELSIF comb.len > 1 THEN
			s.Add("(assert (and");
			FOR i := 0 TO comb.len - 1 DO s.Char(" "); s.AddStr(comb.Get(i)) END;
			s.Add("))"); s.Char(0AX)
		END;
		s.Add("(assert (not "); s.AddStr(goal); s.Add("))"); s.Char(0AX);
		s.Add("(check-sat)"); s.Char(0AX);
		RETURN s.Done()
	END Query;

	(* --- решатель ------------------------------------------------------- *)

	PROCEDURE NewSolver* (IN z3: ARRAY OF CHAR; timeoutMs: INTEGER): Solver;
		VAR s: Solver;
	BEGIN
		NEW(s); s.path := z3$; s.p := NIL; s.timeoutMs := timeoutMs;
		RETURN s
	END NewSolver;

	PROCEDURE (s: Solver) Close*, NEW;
	BEGIN
		IF s.p # NIL THEN s.p.Kill; s.p.Close(1000); s.p := NIL END
	END Close;

	PROCEDURE (s: Solver) Exchange (cmds: Str; out: ObvBuf.Buffer): BOOLEAN, NEW;
		VAR b: Builder; r: INTEGER;
	BEGIN
		IF s.p = NIL THEN
			s.p := ObvProc.New(s.path); s.p.AddArg("-in");
			IF ~s.p.Start() THEN s.p := NIL; RETURN FALSE END
		END;
		b := ObvStr.NewBuilder(); b.AddStr(cmds); b.Char(0AX); b.Add('(echo "' + sentinel + '")'); b.Char(0AX);
		IF ~s.p.SendString(b.Done()^) THEN s.Close; RETURN FALSE END;
		r := s.p.ReadUntil(sentinel + 0AX, s.timeoutMs + 5000, out);
		IF r # ObvProc.ok THEN s.Close; RETURN FALSE END;
		RETURN TRUE
	END Exchange;

	PROCEDURE (s: Solver) Check* (b: SmtBuilder; assumptions: A.Names; goal: Str): INTEGER, NEW;
	(** _check_plain без моделей: unsat — proved, sat — failed, иначе unknown. *)
		VAR q: Builder; out: ObvBuf.Buffer; first: ARRAY 64 OF CHAR; i: INTEGER;
	BEGIN
		q := ObvStr.NewBuilder(); q.Add("(reset)"); q.Char(0AX); q.AddStr(b.Query(assumptions, goal, s.timeoutMs));
		out := ObvBuf.New();
		IF ~s.Exchange(q.Done(), out) THEN RETURN unknown END;
		i := 0;
		WHILE (i < out.len) & (i < LEN(first) - 1) & (out.data[i] # 0AX) & (out.data[i] # 0DX) DO
			first[i] := out.data[i]; INC(i)
		END;
		first[i] := 0X;
		IF first = "unsat" THEN RETURN proved
		ELSIF first = "sat" THEN RETURN failed
		ELSE RETURN unknown
		END
	END Check;

END ObvSmt.
