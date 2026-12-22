MODULE ObvRolesCP;
(** Источник ролей Component Pascal / BlackBox (M8, ADR 0011): роль ASSERT(c, n)
	задаётся кодом трапа по соглашению BlackBox:
		20..59 — предусловие, 60..99 — постусловие, 100..120 — инвариант
		(типа или цикла — по позиции), любой другой код — проверка.
	Classify переносит код из trap в Assert.code (trap := NIL, дальше работает
	обычный конвейер --pure) и проверяет позиции, которые видны без анализа
	префикса процедуры:
		- код инварианта допустим только среди ведущих ASSERT тела цикла или в
		  процедуре инварианта типа (<T>Inv/<T>Invariant, тело — одни ASSERT);
		- в процедуре инварианта типа все ASSERT несут код инварианта;
		- коды пред- и постусловий допустимы только на верхнем уровне тела
		  процедуры (точную позицию — ведущие/замыкающие — проверяет ObvPure);
		- ведущий ASSERT тела цикла с кодом проверки получает тег check (не
		  инвариант цикла).
	Код — целый литерал; ASSERT(c) без кода — проверка (в цикле — как в Oberon-07). *)

	IMPORT ObvStr, ObvErrors, A := ObvAst;

	CONST
		none* = 0; pre* = 1; post* = 2; inv* = 3; chk* = 4;	(** классы кода *)

	PROCEDURE Class* (code: INTEGER): INTEGER;
	BEGIN
		IF code = 0 THEN RETURN none
		ELSIF (code >= 20) & (code <= 59) THEN RETURN pre
		ELSIF (code >= 60) & (code <= 99) THEN RETURN post
		ELSIF (code >= 100) & (code <= 120) THEN RETURN inv
		ELSE RETURN chk
		END
	END Class;

	PROCEDURE ClassName (cls: INTEGER; OUT s: ARRAY OF CHAR);
	BEGIN
		CASE cls OF
		| pre: s := "precondition"
		| post: s := "postcondition"
		| inv: s := "invariant"
		ELSE s := "check"
		END
	END ClassName;

	PROCEDURE PosErr* (a: A.Assert; IN where: ARRAY OF CHAR): ObvErrors.Error;
		VAR b: ObvStr.Builder; name: ARRAY 32 OF CHAR;
	BEGIN
		ClassName(Class(a.code), name);
		b := ObvStr.NewBuilder(); b.Add(name); b.Add(" ASSERT (trap code "); b.Int(a.code); b.Add(") ");
		b.Add(where);
		RETURN ObvErrors.New(ObvErrors.semantic, b.Done(), a.line, a.col)
	END PosErr;

	PROCEDURE IsInvName (IN n: ARRAY OF CHAR): BOOLEAN;
		VAR k: INTEGER;
	BEGIN
		k := ObvStr.Len(n);
		RETURN (k >= 3) & (n[k - 3] = "I") & (n[k - 2] = "n") & (n[k - 1] = "v")
			OR (k >= 9) & (n[k - 9] = "I") & (n[k - 8] = "n") & (n[k - 7] = "v") & (n[k - 6] = "a") & (n[k - 5] = "r")
				& (n[k - 4] = "i") & (n[k - 3] = "a") & (n[k - 2] = "n") & (n[k - 1] = "t")
	END IsInvName;

	PROCEDURE TakeCode (a: A.Assert; OUT err: ObvErrors.Error);
	BEGIN
		err := NIL;
		IF a.trap = NIL THEN a.code := 0; RETURN END;
		IF ~(a.trap IS A.IntLit) OR (a.trap(A.IntLit).value <= 0) OR (a.trap(A.IntLit).value > MAX(INTEGER)) THEN
			err := ObvErrors.NewS(ObvErrors.semantic, "--dialect cp: the ASSERT trap code must be a positive integer literal",
				a.trap.line, a.trap.col);
			RETURN
		END;
		a.code := SHORT(a.trap(A.IntLit).value); a.trap := NIL
	END TakeCode;

	PROCEDURE Check* (a: A.Assert);
	(** ASSERT с кодом роли не на месте роли: проверка времени выполнения (код 0, тег check) *)
	BEGIN
		a.code := 0; a.tag := ObvStr.New("check")
	END Check;

	PROCEDURE Walk (stmts: A.List; top, invProc: BOOLEAN; OUT err: ObvErrors.Error);
	(* top — верхний уровень тела процедуры *)
		VAR i, j: INTEGER; s: A.Stmt; lead: BOOLEAN; cls: INTEGER;

		PROCEDURE Loop (body: A.List; VAR e: ObvErrors.Error);
			VAR k, c: INTEGER; x: ANYPTR; leading: BOOLEAN; a: A.Assert;
		BEGIN
			leading := TRUE;
			FOR k := 0 TO body.len - 1 DO
				x := body.Get(k);
				IF leading & (x IS A.Assert) THEN
					a := x(A.Assert);
					IF e = NIL THEN TakeCode(a, e) END;
					IF e = NIL THEN
						c := Class(a.code);
						IF (c = pre) OR (c = post) THEN Check(a); leading := FALSE	(* в цикле — проверка *)
						ELSIF c = chk THEN a.tag := ObvStr.New("check"); leading := FALSE
						END
					END
				ELSE leading := FALSE
				END
			END;
			(* остальное тело цикла: обычный обход (ведущие уже разобраны, trap = NIL) *)
			IF e = NIL THEN Walk(body, FALSE, FALSE, e) END
		END Loop;

	BEGIN
		err := NIL;
		FOR i := 0 TO stmts.len - 1 DO
			IF err # NIL THEN RETURN END;
			s := stmts.Get(i)(A.Stmt);
			WITH s: A.Assert DO
				lead := s.trap = NIL;	(* уже разобран как ведущий ASSERT цикла *)
				IF ~lead THEN TakeCode(s, err) END;
				IF (err = NIL) & ~lead THEN
					cls := Class(s.code);
					IF invProc THEN
						IF cls # inv THEN err := PosErr(s, "in a type-invariant procedure must use an invariant code 100..120") END
					ELSIF (cls = inv) OR ((cls = pre) OR (cls = post)) & ~top THEN
						Check(s)	(* не на своём месте: в BlackBox это просто трап — проверка *)
					END
				END
			| s: A.While DO Loop(s.body, err)
			| s: A.Repeat DO Loop(s.body, err)
			| s: A.For DO Loop(s.body, err)
			| s: A.If DO
				FOR j := 0 TO s.branches.len - 1 DO
					IF err = NIL THEN Walk(s.branches.Get(j)(A.IfBranch).body, FALSE, FALSE, err) END
				END;
				IF err = NIL THEN Walk(s.elseBody, FALSE, FALSE, err) END
			| s: A.Case DO
				FOR j := 0 TO s.branches.len - 1 DO
					IF err = NIL THEN Walk(s.branches.Get(j)(A.CaseBranch).body, FALSE, FALSE, err) END
				END;
				IF err = NIL THEN Walk(s.elseBody, FALSE, FALSE, err) END
			ELSE
			END
		END
	END Walk;

	PROCEDURE OnlyAsserts (body: A.List): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF body.len = 0 THEN RETURN FALSE END;
		FOR i := 0 TO body.len - 1 DO IF ~(body.Get(i) IS A.Assert) THEN RETURN FALSE END END;
		RETURN TRUE
	END OnlyAsserts;

	PROCEDURE Proc (pd: A.ProcDecl; OUT err: ObvErrors.Error);
		VAR i: INTEGER;
	BEGIN
		err := NIL;
		FOR i := 0 TO pd.nested.len - 1 DO
			IF err = NIL THEN Proc(pd.nested.Get(i)(A.ProcDecl), err) END
		END;
		IF err = NIL THEN
			Walk(pd.body, TRUE, IsInvName(pd.name^) & (pd.returnType = NIL) & (pd.params.len = 1) & OnlyAsserts(pd.body), err)
		END
	END Proc;

	PROCEDURE Classify* (m: A.Module; OUT err: ObvErrors.Error);
	(** коды трапов -> Assert.code и проверки позиций (см. заголовок модуля) *)
		VAR i: INTEGER; b: A.List; x: ANYPTR;
	BEGIN
		err := NIL;
		FOR i := 0 TO m.procs.len - 1 DO
			IF err = NIL THEN Proc(m.procs.Get(i)(A.ProcDecl), err) END
		END;
		IF err = NIL THEN
			Walk(m.body, FALSE, FALSE, err);
			(* в теле модуля пред- и постусловий нет *)
			b := m.body;
			FOR i := 0 TO b.len - 1 DO
				x := b.Get(i);
				IF (err = NIL) & (x IS A.Assert) & ((Class(x(A.Assert).code) = pre) OR (Class(x(A.Assert).code) = post)) THEN
					err := PosErr(x(A.Assert), "is not allowed in a module body")
				END
			END
		END
	END Classify;

END ObvRolesCP.
