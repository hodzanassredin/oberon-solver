MODULE ObvLean;
(** Ядро Lean 4 для лемм спецификаций (TASK.md 10.1, ADR 0013).

	Лемма модуля (lemma: Name(params): формула) после ObvVc — замкнутый SMT-терм
	(forall ...) над define-fun-rec sf_F рекурсивных спецификационных функций (10.2).
	Здесь он переводится в теорему Lean 4 (только ядро Lean, без Mathlib):
		sf_F -> noncomputable def F ... termination_by (мера).toNat
		(Lean сам заново проверяет завершение), формула -> theorem Name : ... := by <тактики>.
	Тактики дают: клауза lean: Name: ..., кэш лемм (ключ — sha256 текста определений и
	формулы; запись хранит тактики и версии tool/lean), внешний агент (--agent-cmd:
	stdin — JSON {"kind": "lean", "lemma", "source", "feedback"}, stdout — {"lean": "тактики"}
	или текст тактик) и несколько встроенных попыток. Каждая попытка — процесс lean --stdin в
	своей группе процессов (по сроку убивается вся группа). Доказано, только если lean
	завершился с кодом 0, без строк error и #print axioms показывает лишь propext,
	Classical.choice, Quot.sound (нет sorryAx, ofReduceBool, своих аксиом). Тактики
	с командами верхнего уровня, sorry, native_decide, #, @[ и т. п. отвергаются до запуска.

	Перевод сохраняет смысл SMT: Int -> Int, Bool -> Prop, (Array Int Int) -> Int -> Int
	(select — применение, store — fun j => if j = i then v else a j); div/mod только на
	положительную константу (Int./ и % в Lean — евклидовы, как div/mod SMT-LIB; деление на 0
	в SMT не задано, поэтому не переводится). Непереводимое — отказ, лемма не доказана. *)

	IMPORT ObvStr, ObvMap, ObvBuf, ObvProc, ObvLibc, ObvJsonIo, X := ObvSexp, S := ObvSmt, J := ObvJson, ObvSha256,
		A := ObvAst, Vc := ObvVc, Dialog;

	CONST
		toolVersion = "0.3.0";
		cacheFormat = 1;
		hyp = "hc__";

	TYPE
		Str = ObvStr.Str;
		Builder = ObvStr.Builder;
		Map = ObvMap.Map;
		SortBox = POINTER TO RECORD s: Str END;

		Tr = POINTER TO RECORD	(* состояние перевода *)
			b: S.SmtBuilder;
			err: Str;
			inDef: BOOLEAN;	(* тело определения: ite/and/or/=> — зависимые if (условия видны decreasing_by) *)
			fresh: INTEGER;
			lprefix: Str;	(* lm_<лемма>_ — префикс переменных леммы *)
			reserved: Map;	(* имена определений Lean: связанные переменные не могут их заслонить *)
			cnt: BOOLEAN	(* встречен cnt_arr (COUNT/PERM, TASK.md 10.11): в текст — определение и леммы CntPrelude *)
		END;

	VAR
		leanPath: ARRAY 1024 OF CHAR;
		versionCache: Str;
		tmpSeq: INTEGER;
		lastSource-: Str;	(** текст последнего запуска (отладка) *)

	PROCEDURE SetPath* (IN path: ARRAY OF CHAR);
	BEGIN
		leanPath := path$; versionCache := NIL
	END SetPath;

	PROCEDURE InitPath*;
	(** путь lean из параметра --LEAN= (bin/obv); "" — Lean недоступен *)
		VAR res: INTEGER;
	BEGIN
		leanPath := ""; Dialog.GetPar("LEAN", leanPath, res); IF res # 0 THEN leanPath := "" END; versionCache := NIL
	END InitPath;

	PROCEDURE Available* (): BOOLEAN;
	BEGIN
		RETURN leanPath # ""
	END Available;

	PROCEDURE Version* (): Str;
	(** первая строка lean --version; "unavailable" — не запускается *)
		VAR p: ObvProc.Process; b: ObvBuf.Buffer; r, i, j: INTEGER; t: Str;
	BEGIN
		IF versionCache # NIL THEN RETURN versionCache END;
		IF leanPath = "" THEN RETURN ObvStr.New("unavailable") END;
		p := ObvProc.New(leanPath); p.AddArg("--version"); p.newSession := TRUE; b := ObvBuf.New();
		IF ~p.Start() THEN RETURN ObvStr.New("unavailable") END;
		r := p.Communicate("", 0, 30000, b); p.Kill;
		t := J.Decode(b);
		i := 0; WHILE ObvStr.IsSpace(t[i]) DO INC(i) END;
		j := i; WHILE (t[j] # 0X) & ~ObvStr.IsLineBreak(t[j]) DO INC(j) END;
		IF (r # ObvProc.ok) OR (j = i) THEN RETURN ObvStr.New("unavailable") END;
		versionCache := ObvStr.Sub(t^, i, j - i);
		RETURN versionCache
	END Version;

	(* --- перевод SMT -> Lean ------------------------------------------------- *)

	PROCEDURE IsKeyword (IN s: ARRAY OF CHAR): BOOLEAN;
		CONST words = " at by do else end exists forall from fun have if import in instance let match mut namespace open section show then theorem def where with variable universe lemma example structure class inductive deriving calc Type Prop Sort sorry suffices obtain return mutual private protected partial unsafe local macro syntax notation axiom opaque abbrev True False Not ";
		VAR b: ARRAY 64 OF CHAR; w: ARRAY 1024 OF CHAR; i, k: INTEGER;
	BEGIN
		IF ObvStr.Len(s) > 60 THEN RETURN FALSE END;
		b := " " + s + " "; w := words;
		i := 0;
		WHILE w[i] # 0X DO
			k := 0; WHILE (b[k] # 0X) & (w[i + k] = b[k]) DO INC(k) END;
			IF b[k] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END IsKeyword;

	PROCEDURE PlainName (IN s: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF ~((s[0] >= "A") & (s[0] <= "Z") OR (s[0] >= "a") & (s[0] <= "z")) THEN RETURN FALSE END;
		i := 1;
		WHILE s[i] # 0X DO
			IF ~((s[i] >= "A") & (s[i] <= "Z") OR (s[i] >= "a") & (s[i] <= "z") OR (s[i] >= "0") & (s[i] <= "9") OR (s[i] = "_")) THEN RETURN FALSE END;
			INC(i)
		END;
		RETURN TRUE
	END PlainName;

	PROCEDURE (t: Tr) Fail (IN a, b: ARRAY OF CHAR), NEW;
		VAR s: Builder;
	BEGIN
		IF t.err = NIL THEN s := ObvStr.NewBuilder(); s.Add(a); s.Add(b); t.err := s.Done() END
	END Fail;

	PROCEDURE (t: Tr) Ident (IN s: ARRAY OF CHAR; out: Builder), NEW;
	(* имя Lean: ключевое слово — «s» *)
	BEGIN
		IF ~PlainName(s) THEN t.Fail("identifier cannot be expressed in Lean: ", s); RETURN END;
		IF IsKeyword(s) THEN out.Add("«"); out.Add(s); out.Add("»") ELSE out.Add(s) END
	END Ident;

	PROCEDURE StripPrefix (IN s, p: ARRAY OF CHAR): Str;
	(* s без префикса p; NIL — не начинается с p *)
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (p[i] # 0X) & (s[i] = p[i]) DO INC(i) END;
		IF p[i] # 0X THEN RETURN NIL END;
		RETURN ObvStr.Sub(s, i, ObvStr.Len(s) - i)
	END StripPrefix;

	PROCEDURE LeanSort (IN smt: ARRAY OF CHAR): Str;
	(* NIL — сорт не переводится *)
	BEGIN
		IF smt = "Int" THEN RETURN ObvStr.New("Int")
		ELSIF smt = "Bool" THEN RETURN ObvStr.New("Prop")
		ELSIF smt = "(Array Int Int)" THEN RETURN ObvStr.New("(Int -> Int)")
		END;
		RETURN NIL
	END LeanSort;

	PROCEDURE PutSort (env: Map; IN name: ARRAY OF CHAR; IN sort: ARRAY OF CHAR);
		VAR x: SortBox;
	BEGIN
		NEW(x); x.s := ObvStr.New(sort); env.Put(name, x)
	END PutSort;

	PROCEDURE GetSort (env: Map; IN name: ARRAY OF CHAR): Str;
		VAR v: ANYPTR;
	BEGIN
		v := env.Get(name); IF v = NIL THEN RETURN NIL END;
		RETURN v(SortBox).s
	END GetSort;

	PROCEDURE CopyEnv (env: Map): Map;
		VAR m: Map; i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		m := ObvMap.New();
		FOR i := 0 TO env.Slots() - 1 DO IF env.At(i, k, v, x) THEN m.Put(k^, v) END END;
		RETURN m
	END CopyEnv;

	PROCEDURE IsNumeral (n: X.Node): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF n.atom = NIL THEN RETURN FALSE END;
		i := 0; WHILE (n.atom[i] >= "0") & (n.atom[i] <= "9") DO INC(i) END;
		RETURN (i > 0) & (n.atom[i] = 0X)
	END IsNumeral;

	PROCEDURE ^ (t: Tr) Term (n: X.Node; env, names: Map; out: Builder): Str, NEW;

	PROCEDURE (t: Tr) Name (IN smt: ARRAY OF CHAR; names: Map): Str, NEW;
	(* имя SMT -> имя Lean (переменные лемм и параметры определений — без служебного префикса) *)
		VAR v: ANYPTR;
	BEGIN
		v := names.Get(smt); IF v = NIL THEN RETURN NIL END;
		RETURN v(SortBox).s
	END Name;

	PROCEDURE (t: Tr) Args (n: X.Node; from: INTEGER; env, names: Map; IN sep: ARRAY OF CHAR; IN want: ARRAY OF CHAR; out: Builder), NEW;
		VAR i: INTEGER; s: Str;
	BEGIN
		out.Char("(");
		FOR i := from TO n.Len() - 1 DO
			IF i > from THEN out.Add(sep) END;
			s := t.Term(n.Kid(i), env, names, out);
			IF (t.err = NIL) & (want # "") & ((s = NIL) OR (s^ # want)) THEN t.Fail("sort mismatch in ", X.ToStr(n)^) END
		END;
		out.Char(")")
	END Args;

	PROCEDURE Taken (names: Map; IN lean: ARRAY OF CHAR): BOOLEAN;
	(* имя Lean уже занято переменной вне связывателя (перевод имён должен быть инъективным) *)
		VAR i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		FOR i := 0 TO names.Slots() - 1 DO IF names.At(i, k, v, x) & (v(SortBox).s^ = lean) THEN RETURN TRUE END END;
		RETURN FALSE
	END Taken;

	PROCEDURE (t: Tr) Binders (n: X.Node; env, names: Map; out: Builder): BOOLEAN, NEW;
	(* ((x Int) ...) — в env/names, в out: (x : Int) ... *)
		VAR i: INTEGER; bnd: X.Node; nm, ls, srt: Str; lean: Str;
	BEGIN
		IF n.atom # NIL THEN t.Fail("bad binder list", ""); RETURN FALSE END;
		FOR i := 0 TO n.Len() - 1 DO
			bnd := n.Kid(i);
			IF (bnd.atom # NIL) OR (bnd.Len() # 2) OR (bnd.Kid(0).atom = NIL) THEN t.Fail("bad binder", ""); RETURN FALSE END;
			nm := bnd.Kid(0).atom; srt := X.ToStr(bnd.Kid(1)); ls := LeanSort(srt^);
			IF ls = NIL THEN t.Fail("unsupported sort in Lean translation: ", srt^); RETURN FALSE END;
			lean := NIL; IF t.lprefix # NIL THEN lean := StripPrefix(nm^, t.lprefix^) END;	(* lm_L_x -> x *)
			IF (lean = NIL) OR (lean^ = "") THEN lean := nm END;
			IF ~PlainName(lean^) THEN t.Fail("bound variable cannot be named in Lean: ", nm^); RETURN FALSE END;
			IF t.reserved.Has(lean^) OR Taken(names, lean^) THEN t.Fail("bound variable would capture another name in Lean: ", lean^); RETURN FALSE END;
			PutSort(env, nm^, srt^); PutSort(names, nm^, lean^);
			IF i > 0 THEN out.Char(" ") END;
			out.Char("("); t.Ident(lean^, out); out.Add(" : "); out.AddStr(ls); out.Char(")")
		END;
		RETURN t.err = NIL
	END Binders;

	PROCEDURE (t: Tr) Term (n: X.Node; env, names: Map; out: Builder): Str, NEW;
	(* перевод терма; результат — сорт SMT ("Int", "Bool", "(Array Int Int)"); NIL — ошибка *)
		VAR h: Str; srt, s1, s2: Str; i: INTEGER; f: S.FunDef; env2, names2: Map; nm: Str; j: ARRAY 32 OF CHAR; b: Builder; rest: X.Node;
	BEGIN
		IF t.err # NIL THEN RETURN NIL END;
		IF n.atom # NIL THEN
			IF IsNumeral(n) THEN out.Char("("); out.AddStr(n.atom); out.Add(" : Int)"); RETURN ObvStr.New("Int") END;
			IF n.Is("true") THEN out.Add("True"); RETURN ObvStr.New("Bool") END;
			IF n.Is("false") THEN out.Add("False"); RETURN ObvStr.New("Bool") END;
			srt := GetSort(env, n.atom^); nm := t.Name(n.atom^, names);
			IF (srt = NIL) OR (nm = NIL) THEN t.Fail("free symbol in a lemma (only its parameters may occur): ", n.atom^); RETURN NIL END;
			t.Ident(nm^, out); RETURN srt
		END;
		IF (n.Len() = 0) OR (n.Kid(0).atom = NIL) THEN t.Fail("unsupported term ", X.ToStr(n)^); RETURN NIL END;
		h := n.Kid(0).atom;
		IF h^ = "!" THEN RETURN t.Term(n.Kid(1), env, names, out) END;
		IF (h^ = "+") OR (h^ = "*") OR ((h^ = "-") & (n.Len() > 2)) THEN
			IF h^ = "+" THEN t.Args(n, 1, env, names, " + ", "Int", out)
			ELSIF h^ = "*" THEN t.Args(n, 1, env, names, " * ", "Int", out)
			ELSE t.Args(n, 1, env, names, " - ", "Int", out)
			END;
			RETURN ObvStr.New("Int")
		ELSIF (h^ = "-") & (n.Len() = 2) THEN
			out.Add("(-"); s1 := t.Term(n.Kid(1), env, names, out); out.Char(")");
			IF (s1 = NIL) OR (s1^ # "Int") THEN t.Fail("sort mismatch in ", X.ToStr(n)^) END;
			RETURN ObvStr.New("Int")
		ELSIF ((h^ = "div") OR (h^ = "mod")) & (n.Len() = 3) THEN
			IF ~IsNumeral(n.Kid(2)) OR n.Kid(2).Is("0") THEN
				t.Fail("div/mod by a non-constant or zero divisor is not translated to Lean: ", X.ToStr(n)^); RETURN NIL
			END;
			IF h^ = "div" THEN t.Args(n, 1, env, names, " / ", "Int", out) ELSE t.Args(n, 1, env, names, " % ", "Int", out) END;
			RETURN ObvStr.New("Int")
		ELSIF ((h^ = "<") OR (h^ = "<=") OR (h^ = ">") OR (h^ = ">=")) & (n.Len() = 3) THEN
			b := ObvStr.NewBuilder(); b.Char(" "); b.AddStr(h); b.Char(" ");
			t.Args(n, 1, env, names, b.Done()^, "Int", out); RETURN ObvStr.New("Bool")
		ELSIF ((h^ = "=") OR (h^ = "distinct")) & (n.Len() = 3) THEN
			IF h^ = "distinct" THEN out.Add("(Not ") END;
			out.Char("("); s1 := t.Term(n.Kid(1), env, names, out);
			IF (s1 # NIL) & (s1^ = "Bool") THEN out.Add(" <-> ") ELSE out.Add(" = ") END;
			s2 := t.Term(n.Kid(2), env, names, out); out.Char(")");
			IF h^ = "distinct" THEN out.Char(")") END;
			IF (t.err = NIL) & ((s1 = NIL) OR (s2 = NIL) OR (s1^ # s2^)) THEN t.Fail("sort mismatch in ", X.ToStr(n)^) END;
			RETURN ObvStr.New("Bool")
		ELSIF (h^ = "not") & (n.Len() = 2) THEN
			out.Add("(Not "); s1 := t.Term(n.Kid(1), env, names, out); out.Char(")"); RETURN ObvStr.New("Bool")
		ELSIF ((h^ = "and") OR (h^ = "or") OR (h^ = "=>")) & (n.Len() >= 2) THEN
			IF n.Len() = 2 THEN RETURN t.Term(n.Kid(1), env, names, out) END;
			IF ~t.inDef & (h^ = "or") & (n.Len() = 3) & n.Kid(1).HeadIs("not") & (n.Kid(1).Len() = 2) THEN	(* (or (not a) b) = a -> b *)
				out.Char("("); s1 := t.Term(n.Kid(1).Kid(1), env, names, out); out.Add(" -> "); s2 := t.Term(n.Kid(2), env, names, out); out.Char(")");
				RETURN ObvStr.New("Bool")
			END;
			IF t.inDef THEN	(* условие видно второй части: if hc__ : a then b else ... *)
				INC(t.fresh);
				out.Add("(if "); out.Add(hyp); out.Int(t.fresh); out.Add(" : ");
				IF h^ = "or" THEN out.Add("Not ") END;
				t.inDef := FALSE; s1 := t.Term(n.Kid(1), env, names, out); t.inDef := TRUE; out.Add(" then ");
				IF n.Len() = 3 THEN s2 := t.Term(n.Kid(2), env, names, out)
				ELSE	(* (and a b c) = (and a (and b c)) *)
					rest := X.List(); rest.Add(n.Kid(0)); FOR i := 2 TO n.Len() - 1 DO rest.Add(n.Kid(i)) END;
					s2 := t.Term(rest, env, names, out)
				END;
				IF h^ = "and" THEN out.Add(" else False)") ELSIF h^ = "or" THEN out.Add(" else True)") ELSE out.Add(" else True)") END;
				RETURN ObvStr.New("Bool")
			END;
			IF h^ = "and" THEN t.Args(n, 1, env, names, " /\ ", "Bool", out)
			ELSIF h^ = "or" THEN t.Args(n, 1, env, names, " \/ ", "Bool", out)
			ELSE t.Args(n, 1, env, names, " -> ", "Bool", out)
			END;
			RETURN ObvStr.New("Bool")
		ELSIF (h^ = "ite") & (n.Len() = 4) THEN
			out.Add("(if ");
			IF t.inDef THEN INC(t.fresh); out.Add(hyp); out.Int(t.fresh); out.Add(" : "); t.inDef := FALSE; s1 := t.Term(n.Kid(1), env, names, out); t.inDef := TRUE
			ELSE s1 := t.Term(n.Kid(1), env, names, out)
			END;
			out.Add(" then ");
			s1 := t.Term(n.Kid(2), env, names, out); out.Add(" else ");
			s2 := t.Term(n.Kid(3), env, names, out); out.Char(")");
			IF (t.err = NIL) & ((s1 = NIL) OR (s2 = NIL) OR (s1^ # s2^)) THEN t.Fail("sort mismatch in ", X.ToStr(n)^) END;
			RETURN s1
		ELSIF (h^ = "select") & (n.Len() = 3) THEN
			out.Char("("); s1 := t.Term(n.Kid(1), env, names, out); out.Char(" "); s2 := t.Term(n.Kid(2), env, names, out); out.Char(")");
			IF (t.err = NIL) & ((s1 = NIL) OR (s1^ # "(Array Int Int)") OR (s2 = NIL) OR (s2^ # "Int")) THEN
				t.Fail("unsupported array sort in ", X.ToStr(n)^)
			END;
			RETURN ObvStr.New("Int")
		ELSIF (h^ = "store") & (n.Len() = 4) THEN
			INC(t.fresh); j := "j__"; b := ObvStr.NewBuilder(); b.Add(j); b.Int(t.fresh); j := b.Done()$;
			out.Add("(fun ("); out.Add(j); out.Add(" : Int) => if "); out.Add(j); out.Add(" = ");
			s2 := t.Term(n.Kid(2), env, names, out); out.Add(" then "); s2 := t.Term(n.Kid(3), env, names, out);
			out.Add(" else "); s1 := t.Term(n.Kid(1), env, names, out); out.Char(" "); out.Add(j); out.Char(")");
			IF (t.err = NIL) & ((s1 = NIL) OR (s1^ # "(Array Int Int)")) THEN t.Fail("unsupported array sort in ", X.ToStr(n)^) END;
			RETURN ObvStr.New("(Array Int Int)")
		ELSIF ((h^ = "forall") OR (h^ = "exists")) & (n.Len() = 3) THEN
			env2 := CopyEnv(env); names2 := CopyEnv(names);
			out.Char("("); out.AddStr(h); out.Char(" ");
			IF ~t.Binders(n.Kid(1), env2, names2, out) THEN RETURN NIL END;
			out.Add(", "); s1 := t.Term(n.Kid(2), env2, names2, out); out.Char(")");
			RETURN ObvStr.New("Bool")
		END;
		IF h^ = "cnt_arr" THEN	(* COUNT(a, v, lo, hi), PERM — квантор над ним (TASK.md 10.11) *)
			IF n.Len() # 5 THEN t.Fail("wrong arity of ", h^); RETURN NIL END;
			t.cnt := TRUE; out.Add("(cnt_arr");
			FOR i := 1 TO 4 DO
				out.Char(" "); s1 := t.Term(n.Kid(i), env, names, out);
				IF (t.err = NIL) & ((s1 = NIL) OR ((i = 1) # (s1^ = "(Array Int Int)")) OR ((i > 1) & (s1^ # "Int"))) THEN
					t.Fail("sort mismatch in ", X.ToStr(n)^)
				END
			END;
			out.Char(")"); RETURN ObvStr.New("Int")
		END;
		f := t.b.Fun(h^);
		IF (f # NIL) & (StripPrefix(h^, "sf_") # NIL) THEN
			IF n.Len() - 1 # f.fnames.len THEN t.Fail("wrong arity of ", h^); RETURN NIL END;
			out.Char("("); t.Ident(StripPrefix(h^, "sf_")^, out);
			FOR i := 1 TO n.Len() - 1 DO
				out.Char(" "); s1 := t.Term(n.Kid(i), env, names, out);
				IF (t.err = NIL) & ((s1 = NIL) OR (s1^ # f.fsorts.Get(i - 1)^)) THEN t.Fail("sort mismatch in ", X.ToStr(n)^) END
			END;
			out.Char(")");
			RETURN f.ret
		END;
		t.Fail("SMT operator is not translated to Lean: ", h^); RETURN NIL
	END Term;

	PROCEDURE (t: Tr) Def (f: S.FunDef; out: Builder), NEW;
	(* noncomputable def F (p : S) ... : R := тело  termination_by (мера).toNat *)
		VAR env, names: Map; i: INTEGER; base, p, ls, m: Str; node: X.Node; s: Str;
	BEGIN
		base := StripPrefix(f.name^, "sf_");
		IF base = NIL THEN t.Fail("function without a termination measure cannot be stated in Lean: ", f.name^); RETURN END;
		m := Vc.MeasureOf(f.name^);
		IF m = NIL THEN t.Fail("no termination measure for ", f.name^); RETURN END;
		env := ObvMap.New(); names := ObvMap.New();
		out.Add("noncomputable def "); t.Ident(base^, out);
		FOR i := 0 TO f.fnames.len - 1 DO
			p := StripPrefix(f.fnames.Get(i)^, "sf_"); IF p # NIL THEN p := StripPrefix(p^, base^) END;
			IF (p # NIL) & (p[0] = "_") THEN p := ObvStr.Sub(p^, 1, ObvStr.Len(p^) - 1) ELSE p := f.fnames.Get(i) END;
			ls := LeanSort(f.fsorts.Get(i)^);
			IF ls = NIL THEN t.Fail("unsupported sort in Lean translation: ", f.fsorts.Get(i)^); RETURN END;
			IF ~PlainName(p^) OR t.reserved.Has(p^) OR Taken(names, p^) THEN t.Fail("parameter cannot be named in Lean: ", f.fnames.Get(i)^); RETURN END;
			PutSort(env, f.fnames.Get(i)^, f.fsorts.Get(i)^); PutSort(names, f.fnames.Get(i)^, p^);
			out.Add(" ("); t.Ident(p^, out); out.Add(" : "); out.AddStr(ls); out.Char(")")
		END;
		ls := LeanSort(f.ret^); IF ls = NIL THEN t.Fail("unsupported result sort ", f.ret^); RETURN END;
		out.Add(" : "); out.AddStr(ls); out.Add(" :="); out.Char(0AX); out.Add("  ");
		node := X.ParseOne(f.body^); IF node = NIL THEN t.Fail("cannot parse ", f.body^); RETURN END;
		t.inDef := TRUE; s := t.Term(node, env, names, out); t.inDef := FALSE;
		IF (t.err = NIL) & ((s = NIL) OR (s^ # f.ret^)) THEN t.Fail("sort mismatch in the body of ", f.name^) END;
		out.Char(0AX); out.Add("termination_by (");
		node := X.ParseOne(m^); IF node = NIL THEN t.Fail("cannot parse ", m^); RETURN END;
		s := t.Term(node, env, names, out);
		out.Add(").toNat"); out.Char(0AX);
		out.Add("decreasing_by all_goals (first | omega | (simp_wf; omega))"); out.Char(0AX); out.Char(0AX)
	END Def;

	PROCEDURE CntPrelude (out: Builder);
	(* cnt_arr — число k из [lo, hi) с a k = v (то же определение, что lean/CountAxioms.lean и Smt.CntBody);
		две доверенные аксиомы ObvSmt.CountPreamble здесь — теоремы cnt_arr_empty, cnt_arr_store (доказаны
		в тексте, Lean их перепроверяет), плюс cnt_arr_step и cnt_arr_split для тактик лемм (TASK.md 10.11) *)
		PROCEDURE L (IN s: ARRAY OF CHAR);
		BEGIN
			out.Add(s); out.Char(0AX)
		END L;
	BEGIN
		L("def cnt_arr (a : Int -> Int) (v lo hi : Int) : Int :=");
		L("  if h : hi <= lo then 0 else cnt_arr a v lo (hi - 1) + (if a (hi - 1) = v then 1 else 0)");
		L("termination_by (hi - lo).toNat");
		L("decreasing_by omega");
		L("");
		L("theorem cnt_arr_step (a : Int -> Int) (v lo hi : Int) (h : Not (hi <= lo)) :");
		L("    cnt_arr a v lo hi = cnt_arr a v lo (hi - 1) + (if a (hi - 1) = v then 1 else 0) := by");
		L("  rw [cnt_arr]; simp [h]");
		L("");
		L("theorem cnt_arr_empty (a : Int -> Int) (v lo hi : Int) (h : hi <= lo) : cnt_arr a v lo hi = 0 := by");
		L("  rw [cnt_arr]; simp [h]");
		L("");
		L("theorem cnt_arr_store_aux (a : Int -> Int) (i w v lo : Int) :");
		L("    forall (n : Nat) (hi : Int), (hi - lo).toNat = n ->");
		L("    cnt_arr (fun k => if k = i then w else a k) v lo hi =");
		L("      cnt_arr a v lo hi + (if lo <= i /\ i < hi then (if w = v then 1 else 0) - (if a i = v then 1 else 0) else 0) := by");
		L("  intro n");
		L("  induction n with");
		L("  | zero =>");
		L("    intro hi hn");
		L("    have h : hi <= lo := by omega");
		L("    rw [cnt_arr_empty _ _ _ _ h, cnt_arr_empty _ _ _ _ h]");
		L("    have : Not (lo <= i /\ i < hi) := by omega");
		L("    simp [this]");
		L("  | succ n ih =>");
		L("    intro hi hn");
		L("    have h : Not (hi <= lo) := by omega");
		L("    rw [cnt_arr_step _ _ _ _ h, cnt_arr_step _ _ _ _ h, ih (hi - 1) (by omega)]");
		L("    by_cases hk : hi - 1 = i");
		L("    . subst hk");
		L("      have h1 : Not (lo <= hi - 1 /\ hi - 1 < hi - 1) := by omega");
		L("      have h2 : lo <= hi - 1 /\ hi - 1 < hi := by omega");
		L("      by_cases hw : w = v <;> by_cases ha : a (hi - 1) = v <;> simp [h2, hw, ha] <;> omega");
		L("    . by_cases hr : lo <= i /\ i < hi - 1");
		L("      . have h2 : lo <= i /\ i < hi := by omega");
		L("        simp [hk, hr, h2]; omega");
		L("      . have h2 : Not (lo <= i /\ i < hi) := by omega");
		L("        simp [hk, hr, h2]");
		L("");
		L("theorem cnt_arr_store (a : Int -> Int) (i w v lo hi : Int) :");
		L("    cnt_arr (fun k => if k = i then w else a k) v lo hi =");
		L("      cnt_arr a v lo hi + (if lo <= i /\ i < hi then (if w = v then 1 else 0) - (if a i = v then 1 else 0) else 0) :=");
		L("  cnt_arr_store_aux a i w v lo _ hi rfl");
		L("");
		L("theorem cnt_arr_split_aux (a : Int -> Int) (v lo m : Int) (hm : lo <= m) :");
		L("    forall (n : Nat) (hi : Int), (hi - m).toNat = n -> m <= hi ->");
		L("    cnt_arr a v lo hi = cnt_arr a v lo m + cnt_arr a v m hi := by");
		L("  intro n");
		L("  induction n with");
		L("  | zero =>");
		L("    intro hi hn hh");
		L("    have e : hi = m := by omega");
		L("    subst e; rw [cnt_arr_empty a v hi hi (by omega)]; omega");
		L("  | succ n ih =>");
		L("    intro hi hn hh");
		L("    rw [cnt_arr_step a v lo hi (by omega), cnt_arr_step a v m hi (by omega), ih (hi - 1) (by omega) (by omega)]; omega");
		L("");
		L("theorem cnt_arr_split (a : Int -> Int) (v lo m hi : Int) (h1 : lo <= m) (h2 : m <= hi) :");
		L("    cnt_arr a v lo hi = cnt_arr a v lo m + cnt_arr a v m hi :=");
		L("  cnt_arr_split_aux a v lo m h1 _ hi rfl h2");
		L("")
	END CntPrelude;

	PROCEDURE LeanConst (IN smt: ARRAY OF CHAR; names: Map; t: Tr): Str;
	(* имя Lean свободной константы SMT (TASK.md 13.6, --lean-wp): буквы, цифры, «_», префикс c_, без совпадений *)
		VAR b: Builder; i, k: INTEGER; ch: CHAR; base, nm: Str;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("c_");
		FOR i := 0 TO ObvStr.Len(smt) - 1 DO
			ch := smt[i];
			IF (ch >= "A") & (ch <= "Z") OR (ch >= "a") & (ch <= "z") OR (ch >= "0") & (ch <= "9") THEN b.Char(ch)
			ELSIF ch # "|" THEN b.Char("_")
			END
		END;
		base := b.Done(); nm := base; k := 0;
		WHILE t.reserved.Has(nm^) OR Taken(names, nm^) DO
			INC(k); b := ObvStr.NewBuilder(); b.AddStr(base); b.Char("_"); b.Int(k); nm := b.Done()
		END;
		RETURN nm
	END LeanConst;

	PROCEDURE Translate (b: S.SmtBuilder; goal: Str; IN name: ARRAY OF CHAR; free: A.Names; OUT err: Str): Str;
	(** текст Lean до «:= by» включительно; NIL — отказ (err). free — свободные константы SMT goal (сорта из
		b.decls): параметры теоремы (TASK.md 13.6, --lean-wp); NIL — замкнутая формула (леммы) *)
		VAR t: Tr; out, s, hd: Builder; funs: A.List; i: INTEGER; node: X.Node; srt, base, ls, nm: Str; env, names: Map;
	BEGIN
		NEW(t); t.b := b; t.err := NIL; t.inDef := FALSE; t.fresh := 0; t.reserved := ObvMap.New(); t.cnt := FALSE;
		t.reserved.Put("cnt_arr", NIL); t.reserved.Put("cnt_arr_step", NIL); t.reserved.Put("cnt_arr_empty", NIL);
		t.reserved.Put("cnt_arr_store", NIL); t.reserved.Put("cnt_arr_store_aux", NIL); t.reserved.Put("cnt_arr_split", NIL); t.reserved.Put("cnt_arr_split_aux", NIL);
		s := ObvStr.NewBuilder(); s.Add("lm_"); s.Add(name); s.Char("_"); t.lprefix := s.Done();
		IF ~PlainName(name) OR IsKeyword(name) THEN err := ObvStr.New("lemma name cannot be used in Lean"); RETURN NIL END;
		hd := ObvStr.NewBuilder();
		hd.Add("set_option autoImplicit false"); hd.Char(0AX);
		hd.Add("set_option maxHeartbeats 400000"); hd.Char(0AX);
		hd.Add("set_option linter.unusedVariables false"); hd.Char(0AX);
		hd.Add("open Classical"); hd.Char(0AX); hd.Char(0AX);
		out := ObvStr.NewBuilder();
		funs := b.UsedFunctions(goal^);
		FOR i := 0 TO funs.len - 1 DO
			base := StripPrefix(funs.Get(i)(S.FunDef).name^, "sf_"); IF base # NIL THEN t.reserved.Put(base^, NIL) END
		END;
		t.reserved.Put(name, NIL);
		FOR i := 0 TO funs.len - 1 DO t.Def(funs.Get(i)(S.FunDef), out) END;
		node := X.ParseOne(goal^);
		IF node = NIL THEN t.Fail("cannot parse the lemma formula", "") END;
		out.Add("theorem "); t.Ident(name, out);
		env := ObvMap.New(); names := ObvMap.New();
		IF free # NIL THEN
			FOR i := 0 TO free.len - 1 DO
				srt := b.DeclSort(free.Get(i)^); ls := NIL; IF srt # NIL THEN ls := LeanSort(srt^) END;
				IF ls = NIL THEN
					IF srt = NIL THEN t.Fail("undeclared symbol: ", free.Get(i)^) ELSE t.Fail("unsupported sort in Lean translation: ", srt^) END
				ELSE
					nm := LeanConst(free.Get(i)^, names, t); PutSort(env, free.Get(i)^, srt^); PutSort(names, free.Get(i)^, nm^);
					out.Add(" ("); out.AddStr(nm); out.Add(" : "); out.AddStr(ls); out.Char(")")
				END
			END
		END;
		out.Add(" : ");
		IF t.err = NIL THEN srt := t.Term(node, env, names, out) END;
		IF (t.err = NIL) & ((srt = NIL) OR (srt^ # "Bool")) THEN t.Fail("lemma is not a formula", "") END;
		out.Add(" := by"); out.Char(0AX);
		err := t.err;
		IF err # NIL THEN RETURN NIL END;
		IF t.cnt THEN CntPrelude(hd) END;
		hd.AddStr(out.Done());
		RETURN hd.Done()
	END Translate;

	(* --- проверка тактик ------------------------------------------------------ *)

	PROCEDURE Sanitize (script: Str; OUT why: Str): BOOLEAN;
	(* тактики без команд верхнего уровня и обходов ядра *)
		CONST bad = " sorry admit axiom axioms native_decide decide_native implemented_by extern unsafe macro macro_rules syntax elab elab_rules notation infix infixl infixr prefix postfix set_option opaque import attribute instance theorem lemma def abbrev example decreasing_by termination_by partial mutual namespace section end open export universe variable initialize builtin_initialize run_cmd run_tac run_elab run_meta Lean ofReduceBool trustCompiler debug private protected noncomputable structure inductive class deriving omit include where ";
		VAR i, k, n: INTEGER; w: ARRAY 128 OF CHAR; s: Builder; ws: ARRAY 1024 OF CHAR; ch: CHAR;

		PROCEDURE InBad (IN x: ARRAY OF CHAR): BOOLEAN;
			VAR b: ARRAY 132 OF CHAR; p, q: INTEGER;
		BEGIN
			b := " " + x + " "; p := 0;
			WHILE ws[p] # 0X DO
				q := 0; WHILE (b[q] # 0X) & (ws[p + q] = b[q]) DO INC(q) END;
				IF b[q] = 0X THEN RETURN TRUE END;
				INC(p)
			END;
			RETURN FALSE
		END InBad;

	BEGIN
		why := NIL; ws := bad;
		IF (script = NIL) OR (script^ = "") THEN why := ObvStr.New("empty tactic script"); RETURN FALSE END;
		n := ObvStr.Len(script^);
		IF n > 20000 THEN why := ObvStr.New("tactic script is too long"); RETURN FALSE END;
		i := 0;
		WHILE i < n DO
			ch := script[i];
			IF (ch = "#") OR (ch = "@") & (i + 1 < n) & (script[i + 1] = "[") OR (ch = 0X) THEN
				why := ObvStr.New("tactic script contains '#' or '@[' (commands and attributes are not allowed)"); RETURN FALSE
			END;
			IF (ch >= "A") & (ch <= "Z") OR (ch >= "a") & (ch <= "z") OR (ch = "_") THEN
				k := 0;
				WHILE (i < n) & ((script[i] >= "A") & (script[i] <= "Z") OR (script[i] >= "a") & (script[i] <= "z") OR (script[i] = "_")
					OR (script[i] >= "0") & (script[i] <= "9") OR (script[i] = "'") OR (script[i] = "!") OR (script[i] = "?")) DO
					IF k < LEN(w) - 1 THEN w[k] := script[i]; INC(k) END; INC(i)
				END;
				w[k] := 0X;
				IF InBad(w) THEN
					s := ObvStr.NewBuilder(); s.Add("tactic script uses the forbidden word '"); s.Add(w); s.Add("'");
					why := s.Done(); RETURN FALSE
				END
			ELSE INC(i)
			END
		END;
		RETURN TRUE
	END Sanitize;

	PROCEDURE AxiomsOk (IN out: ARRAY OF CHAR; IN name: ARRAY OF CHAR; OUT why: Str): BOOLEAN;
	(* строка #print axioms: только propext, Classical.choice, Quot.sound *)
		VAR i, j, k, n: INTEGER; head1, head2: ARRAY 256 OF CHAR; ax: ARRAY 128 OF CHAR; s: Builder; found: BOOLEAN;

		PROCEDURE At (IN p: ARRAY OF CHAR; from: INTEGER): BOOLEAN;
			VAR q: INTEGER;
		BEGIN
			q := 0; WHILE (p[q] # 0X) & (out[from + q] = p[q]) DO INC(q) END;
			RETURN p[q] = 0X
		END At;

	BEGIN
		why := NIL; n := ObvStr.Len(out);
		head1 := "'" + name + "' depends on axioms: ["; head2 := "'" + name + "' does not depend on any axioms";
		found := FALSE; i := 0;
		WHILE (i < n) & ~found DO
			IF ((i = 0) OR (out[i - 1] = 0AX)) & At(head2, i) THEN RETURN TRUE END;
			IF ((i = 0) OR (out[i - 1] = 0AX)) & At(head1, i) THEN found := TRUE; i := i + ObvStr.Len(head1) ELSE INC(i) END
		END;
		IF ~found THEN why := ObvStr.New("lean did not report the axioms of the theorem"); RETURN FALSE END;
		WHILE (i < n) & (out[i] # "]") DO
			WHILE (i < n) & ((out[i] = " ") OR (out[i] = ",") OR (out[i] = 0AX)) DO INC(i) END;
			k := 0; WHILE (i < n) & (out[i] # ",") & (out[i] # "]") & (out[i] # " ") & (out[i] # 0AX) DO IF k < LEN(ax) - 1 THEN ax[k] := out[i]; INC(k) END; INC(i) END;
			ax[k] := 0X;
			IF (ax # "") & (ax # "propext") & (ax # "Classical.choice") & (ax # "choice") & (ax # "Quot.sound") THEN	(* choice — Classical.choice под open Classical *)
				s := ObvStr.NewBuilder(); s.Add("theorem depends on the axiom "); s.Add(ax); why := s.Done(); RETURN FALSE
			END
		END;
		j := 0; RETURN TRUE
	END AxiomsOk;

	PROCEDURE HasError (IN out: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0;
		WHILE out[i] # 0X DO
			IF (out[i] = "e") & (out[i + 1] = "r") & (out[i + 2] = "r") & (out[i + 3] = "o") & (out[i + 4] = "r") & (out[i + 5] = ":") THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END HasError;

	PROCEDURE Short (t: Str): Str;
		VAR n: INTEGER;
	BEGIN
		n := ObvStr.Len(t^); IF n <= 1500 THEN RETURN t END;
		RETURN ObvStr.Sub(t^, 0, 1500)
	END Short;

	PROCEDURE Run (pre: Str; script: Str; IN name: ARRAY OF CHAR; timeoutMs: INTEGER; OUT msg: Str): BOOLEAN;
	(* один запуск lean --stdin; TRUE — теорема принята ядром Lean с разрешёнными аксиомами *)
		VAR src: Builder; data, out: ObvBuf.Buffer; p: ObvProc.Process; r, i: INTEGER; text, why: Str; s: Builder;
	BEGIN
		msg := NIL;
		IF ~Sanitize(script, why) THEN msg := why; RETURN FALSE END;
		src := ObvStr.NewBuilder(); src.AddStr(pre); src.Add("  ");
		FOR i := 0 TO ObvStr.Len(script^) - 1 DO
			IF script[i] = 0AX THEN src.Char(0AX); src.Add("  ") ELSIF script[i] # 0DX THEN src.Char(script[i]) END
		END;
		src.Char(0AX); src.Char(0AX);
		src.Add("#print axioms "); src.Add(name); src.Char(0AX);
		lastSource := src.Done();
		data := ObvBuf.New(); data.AddString(lastSource^);
		p := ObvProc.New(leanPath); p.AddArg("--stdin"); p.newSession := TRUE;
		IF ~p.Start() THEN msg := ObvStr.New("lean could not be started"); RETURN FALSE END;
		out := ObvBuf.New();
		r := p.Communicate(data.data^, data.len, timeoutMs, out);
		IF r # ObvProc.ok THEN
			p.Kill;
			IF r = ObvProc.timeout THEN
				s := ObvStr.NewBuilder(); s.Add("lean timed out after "); s.Int(timeoutMs DIV 1000); s.Char("s"); msg := s.Done()
			ELSE msg := ObvStr.New("lean failed: read error")
			END;
			RETURN FALSE
		END;
		text := J.Decode(out); r := p.exitCode; p.Kill;
		IF (r # 0) OR HasError(text^) THEN
			s := ObvStr.NewBuilder(); s.Add("lean rejected the proof (exit "); s.Int(r); s.Add("): "); s.AddStr(Short(text)); msg := s.Done();
			RETURN FALSE
		END;
		IF ~AxiomsOk(text^, name, why) THEN msg := why; RETURN FALSE END;
		RETURN TRUE
	END Run;

	(* --- кэш лемм Lean ------------------------------------------------------- *)

	PROCEDURE ReadCache (path: Str): J.Obj;
		VAR b: ObvBuf.Buffer; v: J.Value; err: Str; o: J.Obj;
	BEGIN
		o := NIL;
		IF path # NIL THEN
			b := ObvBuf.New();
			IF ObvJsonIo.ReadFile(path^, b) THEN J.ParseBytes(b, v, err); o := J.AsObj(v) END
		END;
		IF (o = NIL) OR (J.AsObj(o.Get("lemmas")) = NIL) THEN
			o := J.NewObj(); o.Put("format", J.NewInt(cacheFormat)); o.Put("lemmas", J.NewObj())
		END;
		RETURN o
	END ReadCache;

	PROCEDURE WriteCache (path: Str; o: J.Obj);
		VAR b: ObvBuf.Buffer; ok: BOOLEAN;
	BEGIN
		IF path = NIL THEN RETURN END;
		b := ObvBuf.New(); J.DumpsBytes(o, J.indent2, TRUE, b); b.AddChar(0AX);
		ok := ObvJsonIo.WriteFile(path^, b.data^, b.len)
	END WriteCache;

	(* --- агент ----------------------------------------------------------------- *)

	PROCEDURE AskAgent (IN cmd: ARRAY OF CHAR; IN name: ARRAY OF CHAR; pre, feedback: Str; timeoutMs: INTEGER; OUT msg: Str): Str;
	(* внешний агент: NIL — нет предложения (msg — причина) *)
		VAR payload, o: J.Obj; data, out: ObvBuf.Buffer; p: ObvProc.Process; r: INTEGER; text: Str; v: J.Value; err: Str;
			errPath: ARRAY 256 OF CHAR; s: Builder;
	BEGIN
		msg := NIL;
		payload := J.NewObj(); payload.Put("kind", J.NewString("lean")); payload.Put("lemma", J.NewString(name));
		payload.Put("source", J.NewStr(pre));
		IF feedback = NIL THEN payload.Put("feedback", J.NewNull()) ELSE payload.Put("feedback", J.NewStr(feedback)) END;
		data := ObvBuf.New(); J.DumpsBytes(payload, J.spaced, FALSE, data);
		INC(tmpSeq);
		s := ObvStr.NewBuilder(); s.Add("/tmp/obv-lean-agent-"); s.Int(ObvLibc.getpid()); s.Char("-"); s.Int(tmpSeq); s.Add(".err");
		errPath := s.Done()$;
		p := ObvProc.New("/bin/sh"); p.AddArg("-c"); p.AddArg(cmd); p.newSession := TRUE; p.SetStderrFile(errPath);
		IF ~p.Start() THEN msg := ObvStr.New("external agent could not be started"); RETURN NIL END;
		out := ObvBuf.New();
		r := p.Communicate(data.data^, data.len, timeoutMs, out);
		IF r # ObvProc.ok THEN p.Kill; msg := ObvStr.New("external agent timed out"); RETURN NIL END;
		r := p.exitCode; p.Kill;
		IF r # 0 THEN s := ObvStr.NewBuilder(); s.Add("external agent failed with exit code "); s.Int(r); msg := s.Done(); RETURN NIL END;
		text := J.Decode(out);
		J.Parse(text^, v, err); o := J.AsObj(v);
		IF (o # NIL) & (J.AsStr(o.Get("lean")) # NIL) THEN RETURN J.AsStr(o.Get("lean")) END;
		IF (v = NIL) & (ObvStr.Len(text^) > 0) THEN RETURN text END;
		msg := ObvStr.New("external agent proposed no Lean tactics"); RETURN NIL
	END AskAgent;

	(* --- доказательство леммы ---------------------------------------------------- *)

	PROCEDURE ProveSource* (pre: Str; IN name: ARRAY OF CHAR; script, agentCmd, cachePath: Str;
		timeoutMs, agentTimeoutMs: INTEGER; OUT used: Str; OUT msg: Str): BOOLEAN;
	(** pre — текст Lean до «:= by» включительно с теоремой name (ObvFolLean: пакеты prove, TASK.md 10.1);
		попытки: клауза script, кэш (ключ — sha256 pre), агент, встроенные тактики *)
		VAR err, key, cached, cand, feedback, m: Str; cache, lemmas, e, ver: J.Obj; tried: Map; attempt, i: INTEGER;
			builtin: ARRAY 4 OF ARRAY 64 OF CHAR; s: Builder; ok: BOOLEAN;

		PROCEDURE Try (c: Str; IN source: ARRAY OF CHAR): BOOLEAN;
			VAR mm: Str; sb: Builder;
		BEGIN
			IF (c = NIL) OR tried.Has(c^) THEN RETURN FALSE END;
			tried.Put(c^, NIL);
			IF Run(pre, c, name, timeoutMs, mm) THEN
				used := c; msg := ObvStr.New(source); RETURN TRUE
			END;
			feedback := mm;
			sb := ObvStr.NewBuilder();
			IF m # NIL THEN sb.AddStr(m); sb.Add("; ") END;
			sb.Add(source); sb.Add(": "); sb.AddStr(Short(mm)); m := sb.Done();
			RETURN FALSE
		END Try;

	BEGIN
		used := NIL; msg := NIL; m := NIL; feedback := NIL;
		IF leanPath = "" THEN msg := ObvStr.New("lean is not available"); RETURN FALSE END;
		key := ObvSha256.OfString(pre^);
		cache := ReadCache(cachePath); lemmas := J.AsObj(cache.Get("lemmas"));
		cached := NIL; e := J.AsObj(lemmas.Get(key^));
		IF e # NIL THEN cached := J.AsStr(e.Get("script")) END;
		tried := ObvMap.New(); ok := FALSE;
		IF Try(script, "lean clause") THEN ok := TRUE
		ELSIF Try(cached, "lemma cache") THEN ok := TRUE
		ELSE
			IF agentCmd # NIL THEN
				attempt := 0;
				WHILE ~ok & (attempt < 2) DO
					INC(attempt);
					cand := AskAgent(agentCmd^, name, pre, feedback, agentTimeoutMs, err);
					IF cand = NIL THEN
						s := ObvStr.NewBuilder(); IF m # NIL THEN s.AddStr(m); s.Add("; ") END; s.AddStr(err); m := s.Done(); attempt := 2
					ELSIF Try(cand, "agent") THEN ok := TRUE
					END
				END
			END;
			builtin[0] := "intros; omega"; builtin[1] := "intros; simp_all"; builtin[2] := "intros; simp_all <;> omega"; builtin[3] := "decide";
			i := 0;
			WHILE ~ok & (i < 4) DO IF Try(ObvStr.New(builtin[i]), "built-in tactics") THEN ok := TRUE END; INC(i) END
		END;
		IF ok THEN
			e := J.NewObj(); e.Put("name", J.NewString(name)); e.Put("script", J.NewStr(used));
			ver := J.NewObj(); ver.Put("lean", J.NewStr(Version())); ver.Put("tool", J.NewString(toolVersion)); e.Put("versions", ver);
			lemmas.Put(key^, e); WriteCache(cachePath, cache);
			RETURN TRUE
		END;
		msg := m; IF msg = NIL THEN msg := ObvStr.New("no Lean tactics to try") END;
		RETURN FALSE
	END ProveSource;

	PROCEDURE Prove* (b: S.SmtBuilder; goal: Str; IN name: ARRAY OF CHAR; script, agentCmd, cachePath: Str;
		timeoutMs, agentTimeoutMs: INTEGER; OUT used: Str; OUT msg: Str): BOOLEAN;
	(** TRUE — лемма goal доказана Lean (used — принятые тактики); msg — причина отказа или источник тактик *)
		VAR pre, err: Str; s: Builder;
	BEGIN
		used := NIL; msg := NIL;
		IF leanPath = "" THEN msg := ObvStr.New("lean is not available"); RETURN FALSE END;
		pre := Translate(b, goal, name, NIL, err);
		IF pre = NIL THEN s := ObvStr.NewBuilder(); s.Add("lemma cannot be stated in Lean: "); s.AddStr(err); msg := s.Done(); RETURN FALSE END;
		RETURN ProveSource(pre, name, script, agentCmd, cachePath, timeoutMs, agentTimeoutMs, used, msg)
	END Prove;

	PROCEDURE WpTheorem* (b: S.SmtBuilder; facts: A.Names; wp: Str; IN name: ARRAY OF CHAR; OUT err: Str): Str;
	(** TASK.md 13.6 (--lean-wp): условие процедуры «факты => WP программы IVL» как теорема Lean (текст до «:= by»);
		свободные константы SMT (значения SSA, havoc) — параметры теоремы; NIL — вне фрагмента перевода (err) *)
		VAR g: Builder; i: INTEGER; goal: Str;
	BEGIN
		g := ObvStr.NewBuilder();
		IF (facts # NIL) & (facts.len > 0) THEN
			g.Add("(=> (and true");
			FOR i := 0 TO facts.len - 1 DO g.Char(" "); g.AddStr(facts.Get(i)) END;
			g.Add(") "); g.AddStr(wp); g.Char(")")
		ELSE g.AddStr(wp)
		END;
		goal := g.Done();
		IF ~PlainName(name) OR IsKeyword(name) THEN err := ObvStr.New("procedure name cannot be used in Lean"); RETURN NIL END;
		RETURN Translate(b, goal, name, b.UsedNames(goal^), err)
	END WpTheorem;

	PROCEDURE ProveWp* (pre: Str; IN name: ARRAY OF CHAR; timeoutMs: INTEGER; OUT used, msg: Str): BOOLEAN;
	(** теорема WpTheorem встроенными тактиками (без кэша и агента); TRUE — принята ядром Lean *)
	BEGIN
		RETURN ProveSource(pre, name, NIL, NIL, NIL, timeoutMs, 0, used, msg)
	END ProveWp;

BEGIN
	leanPath := ""; versionCache := NIL; tmpSeq := 0
END ObvLean.
