MODULE ObvRoles;
(** Роли ASSERT (roles.py): виды ролей, проверка тега ASSERT(c) (*@ tag *)
	(для парсера) и источник ролей Oberon-07 (Oberon07RoleSource, M3):
	роль ASSERT, ведущие инварианты цикла, контракт цикла, предикаты
	инварианта типа, проверка тела. Ошибки — через OUT err. *)

	IMPORT ObvStr, ObvErrors, A := ObvAst;

	CONST
		precondition* = 0; postcondition* = 1; loopInvariant* = 2; loopVariant* = 3;
		typeInvariant* = 4; moduleInvariant* = 5; check* = 6;
		allowedTags = "loop invariant, check, requires [#n], ensures [#n]";

	TYPE
		LoopContract* = POINTER TO RECORD
			invariants*: A.List;	(** of A.Assert *)
			variant*: A.Expr;
			variantLine*, variantCol*: INTEGER;
			body*: A.List
		END;

	PROCEDURE Prefix (IN s, p: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (p[i] # 0X) & (s[i] = p[i]) DO INC(i) END;
		RETURN p[i] = 0X
	END Prefix;

	PROCEDURE NormalizeTag* (IN text: ARRAY OF CHAR; line, col: INTEGER; OUT tag: ObvStr.Str; OUT err: ObvErrors.Error);
	(** normalize_tag: пробелы схлопываются, регистр нижний; затем
		^(loop invariant|check|requires|ensures)(\s*#\s*\d+)?$ *)
		VAR b: ObvStr.Builder; t: ObvStr.Str; i, n, k, from, to: INTEGER; head: ARRAY 16 OF CHAR; ok: BOOLEAN;
			digits: ObvStr.Builder;
	BEGIN
		tag := NIL; err := NIL;
		b := ObvStr.NewBuilder(); i := 0;
		WHILE text[i] # 0X DO
			WHILE ObvStr.IsSpace(text[i]) DO INC(i) END;
			IF text[i] # 0X THEN
				IF b.len > 0 THEN b.Char(" ") END;
				WHILE (text[i] # 0X) & ~ObvStr.IsSpace(text[i]) DO b.Char(ObvStr.Lower(text[i])); INC(i) END
			END
		END;
		t := b.Done(); n := ObvStr.Len(t^);
		IF Prefix(t^, "loop invariant") THEN head := "loop invariant"
		ELSIF Prefix(t^, "check") THEN head := "check"
		ELSIF Prefix(t^, "requires") THEN head := "requires"
		ELSIF Prefix(t^, "ensures") THEN head := "ensures"
		ELSE head := ""
		END;
		k := ObvStr.Len(head); ok := k > 0; digits := ObvStr.NewBuilder();
		IF ok & (k < n) THEN
			(* (\s*#\s*\d+) до конца *)
			i := k; IF t[i] = " " THEN INC(i) END;
			IF t[i] = "#" THEN
				INC(i); IF t[i] = " " THEN INC(i) END;
				from := i; WHILE (t[i] >= "0") & (t[i] <= "9") DO digits.Char(t[i]); INC(i) END;
				ok := (i > from) & (i = n)
			ELSE ok := FALSE
			END
		END;
		IF ~ok THEN
			(* text.strip() *)
			from := 0; WHILE ObvStr.IsSpace(text[from]) DO INC(from) END;
			to := ObvStr.Len(text); WHILE (to > from) & ObvStr.IsSpace(text[to - 1]) DO DEC(to) END;
			b := ObvStr.NewBuilder();
			b.Add("unknown ASSERT role tag (*@ "); b.AddStr(ObvStr.Sub(text, from, to - from));
			b.Add(" *); allowed tags: "); b.Add(allowedTags);
			err := ObvErrors.New(ObvErrors.parse, b.Done(), line, col);
			RETURN
		END;
		IF (head = "loop invariant") OR (head = "check") THEN
			IF digits.len > 0 THEN
				b := ObvStr.NewBuilder(); b.Add("tag '"); b.Add(head); b.Add("' takes no number");
				err := ObvErrors.New(ObvErrors.parse, b.Done(), line, col);
				RETURN
			END;
			tag := ObvStr.New(head)
		ELSIF digits.len > 0 THEN
			b := ObvStr.NewBuilder(); b.Add(head); b.Add(" #"); b.AddStr(digits.Done()); tag := b.Done()
		ELSE tag := ObvStr.New(head)
		END
	END NormalizeTag;

	PROCEDURE TagRole* (IN tag: ARRAY OF CHAR): INTEGER;
	BEGIN
		IF Prefix(tag, "loop invariant") THEN RETURN loopInvariant
		ELSIF Prefix(tag, "check") THEN RETURN check
		ELSIF (tag = "unpack") OR (tag = "pack") OR (tag = "unpackobj") OR (tag = "packobj") THEN RETURN check
		ELSIF Prefix(tag, "range:") OR Prefix(tag, "range-fact:") THEN RETURN check	(* диапазоны (ObvFormal, 13.11): разбирает ObvVc *)
		ELSIF Prefix(tag, "ownership:") OR Prefix(tag, "ownership-fact:") THEN RETURN check	(* владение (ObvFormal, 13.10): призрачный, разбирает ObvVc *)	(* Formal.Unpack/Pack (ObvFormal, 13.5): призрачный, разбирает ObvVc *)
		ELSIF Prefix(tag, "machine:") THEN RETURN check	(* машины состояний (ObvFormal, TASK.md 16): призрачный, разбирает ObvVc *)
		ELSIF Prefix(tag, "requires") THEN RETURN precondition
		ELSE ASSERT(Prefix(tag, "ensures"), 20); RETURN postcondition
		END
	END TagRole;

	PROCEDURE RoleName* (role: INTEGER; OUT s: ARRAY OF CHAR);
	(** Role.value *)
	BEGIN
		CASE role OF
		| precondition: s := "precondition"
		| postcondition: s := "postcondition"
		| loopInvariant: s := "loop invariant"
		| loopVariant: s := "loop variant"
		| typeInvariant: s := "type invariant"
		| moduleInvariant: s := "module invariant"
		| check: s := "check"
		END
	END RoleName;

	PROCEDURE Sem (IN msg: ARRAY OF CHAR; line, col: INTEGER): ObvErrors.Error;
	BEGIN
		RETURN ObvErrors.NewS(ObvErrors.semantic, msg, line, col)
	END Sem;

	PROCEDURE AssertRole* (s: A.Assert; OUT role: INTEGER; OUT err: ObvErrors.Error);
	(** Oberon07RoleSource.assert_role *)
	BEGIN
		err := NIL; role := check;
		IF s.trap # NIL THEN err := Sem("Oberon-07 ASSERT takes exactly one argument", s.line, s.col); RETURN END;
		IF s.tag = NIL THEN RETURN END;
		role := TagRole(s.tag^);
		IF role = loopInvariant THEN
			err := Sem("ASSERT tagged (*@ loop invariant *) must be one of the leading statements of a WHILE/REPEAT/FOR body",
				s.line, s.col)
		END
	END AssertRole;

	PROCEDURE LeadingInvariants* (body: A.List): A.List;
		VAR out: A.List; i: INTEGER; x: ANYPTR;
	BEGIN
		out := A.NewList(); i := 0;
		LOOP
			IF i >= body.len THEN EXIT END;
			x := body.Get(i);
			IF ~(x IS A.Assert) THEN EXIT END;
			IF (x(A.Assert).tag # NIL) & (TagRole(x(A.Assert).tag^) # loopInvariant) THEN EXIT END;
			out.Add(x); INC(i)
		END;
		RETURN out
	END LeadingInvariants;

	PROCEDURE GetLoopContract* (body: A.List; ann: A.LoopAnnotation; line, col: INTEGER; OUT lc: LoopContract;
		OUT err: ObvErrors.Error);
	(** loop_contract: ведущие ASSERT и (*@ invariant *) заголовка (ghost) *)
		VAR i: INTEGER; g: A.Assert; e: A.Expr;
	BEGIN
		err := NIL; NEW(lc); lc.invariants := LeadingInvariants(body); lc.body := A.NewList();
		FOR i := lc.invariants.len TO body.len - 1 DO lc.body.Add(body.Get(i)) END;
		IF ann # NIL THEN
			FOR i := 0 TO ann.invariants.len - 1 DO
				e := ann.invariants.Get(i)(A.Expr);
				NEW(g); g.cond := e; g.trap := NIL; g.tag := ObvStr.New("loop invariant"); g.ghost := TRUE;
				A.SetPos(g, e.line, e.col); lc.invariants.Add(g)
			END;
			lc.variant := ann.variant; lc.variantLine := ann.variantLine; lc.variantCol := ann.variantCol
		END;
		IF lc.invariants.len = 0 THEN
			err := Sem("loop needs a loop invariant: write leading ASSERT statements at the beginning of its body (ASSERT(TRUE) if there is nothing to state), or an annotation (*@ invariant: P *) right after DO/REPEAT",
				line, col);
			lc := NIL
		END
	END GetLoopContract;

	PROCEDURE TypeInvariantPredicates* (body: A.List; procName: ObvStr.Str; OUT preds: A.List; OUT err: ObvErrors.Error);
		VAR i: INTEGER; x: ANYPTR; b: ObvStr.Builder;
	BEGIN
		err := NIL; preds := A.NewList();
		FOR i := 0 TO body.len - 1 DO
			x := body.Get(i);
			IF (x IS A.Assert) & (x(A.Assert).tag # NIL) THEN
				b := ObvStr.NewBuilder(); b.Add("ASSERT in invariant procedure "); b.Repr(procName^);
				b.Add(" must not carry a role tag; its role is 'type invariant' by position");
				err := ObvErrors.New(ObvErrors.semantic, b.Done(), x(A.Assert).line, x(A.Assert).col);
				RETURN
			END
		END;
		FOR i := 0 TO body.len - 1 DO
			x := body.Get(i); IF x IS A.Assert THEN preds.Add(x(A.Assert).cond) END
		END
	END TypeInvariantPredicates;

	PROCEDURE Walk (stmts, leading: A.List; OUT err: ObvErrors.Error);
		VAR i, j, role: INTEGER; s: A.Stmt; lead: BOOLEAN;
	BEGIN
		err := NIL;
		FOR i := 0 TO stmts.len - 1 DO
			IF err # NIL THEN RETURN END;
			s := stmts.Get(i)(A.Stmt);
			WITH s: A.Assert DO
				IF s.trap # NIL THEN err := Sem("Oberon-07 ASSERT takes exactly one argument", s.line, s.col); RETURN END;
				IF (s.tag # NIL) & (TagRole(s.tag^) = loopInvariant) THEN
					lead := FALSE; FOR j := 0 TO leading.len - 1 DO IF leading.Get(j) = s THEN lead := TRUE END END;
					IF ~lead THEN AssertRole(s, role, err) END
				END
			| s: A.While DO Walk(s.body, LeadingInvariants(s.body), err)
			| s: A.Repeat DO Walk(s.body, LeadingInvariants(s.body), err)
			| s: A.For DO Walk(s.body, LeadingInvariants(s.body), err)
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO
					IF err = NIL THEN Walk(s.branches.Get(j)(A.IfBranch).body, A.NewList(), err) END
				END;
				IF err = NIL THEN Walk(s.elseBody, A.NewList(), err) END
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO
					IF err = NIL THEN Walk(s.branches.Get(j)(A.CaseBranch).body, A.NewList(), err) END
				END;
				IF err = NIL THEN Walk(s.elseBody, A.NewList(), err) END
			ELSE
			END
		END
	END Walk;

	PROCEDURE ValidateBody* (body: A.List; OUT err: ObvErrors.Error);
	(** validate_body: роль-теги в невозможной позиции, ASSERT с кодом *)
	BEGIN
		Walk(body, A.NewList(), err)
	END ValidateBody;

END ObvRoles.
