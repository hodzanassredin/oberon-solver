MODULE TsFrames;
(* field-precise heap frames (TASK.md 16.6; typestate.md 4.1): a call writes only the heap fields it (transitively)
   assigns, so knowledge about other fields of other or the same objects survives; p^ := ..., unknown code and
   SYSTEM still havoc the whole heap *)
	IMPORT F := Formal;

	TYPE
		Session = POINTER TO RECORD rs: ARRAY 4 OF INTEGER; rsNext, lastId: INTEGER END;
		Pipe = POINTER TO RECORD id, state: INTEGER; dead: BOOLEAN; s: Session END;
		Hook = PROCEDURE (p: Pipe);

	VAR hook: Hook;

	PROCEDURE SendRst (s: Session; sid: INTEGER);	(* writes Session.rs, Session.rsNext *)
	BEGIN
		IF F.check THEN
			F.Requires((s # NIL) & (0 <= s.rsNext) & (s.rsNext < LEN(s.rs))); F.Ensures((0 <= s.rsNext) & (s.rsNext < LEN(s.rs)))
		END;
		s.rs[s.rsNext] := sid; s.rsNext := (s.rsNext + 1) MOD LEN(s.rs)
	END SendRst;

	PROCEDURE Kill (p: Pipe);	(* writes Pipe.dead *)
	BEGIN
		IF F.check THEN F.Requires(p # NIL); F.Ensures(p.dead) END;
		p.dead := TRUE
	END Kill;

	PROCEDURE Reset* (p: Pipe);	(* proved: SendRst keeps p.dead, p.state, p.id; Kill keeps p.state *)
		VAR st, id: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((p # NIL) & (p.s # NIL) & (0 <= p.s.rsNext) & (p.s.rsNext < LEN(p.s.rs)) & ~p.dead) END;
		st := p.state; id := p.id;
		SendRst(p.s, p.id);
		ASSERT(~p.dead & (p.state = st) & (p.id = id));
		Kill(p);
		ASSERT(p.dead & (p.state = st))
	END Reset;

	PROCEDURE Other* (p, q: Pipe);	(* FAIL: Kill(q) may write p.dead (p = q) *)
	BEGIN
		IF F.check THEN F.Requires((p # NIL) & (q # NIL) & ~p.dead) END;
		Kill(q);
		ASSERT(~p.dead)
	END Other;

	PROCEDURE Touch (p: Pipe);	(* writes the whole object: p^ := ... *)
		VAR z: Pipe;
	BEGIN
		IF F.check THEN F.Requires((p # NIL) & (p.s # NIL)) END;
		NEW(z); z.s := p.s; p^ := z^
	END Touch;

	PROCEDURE Whole* (p: Pipe);	(* FAIL: Touch writes every field of p *)
		VAR st: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((p # NIL) & (p.s # NIL)) END;
		st := p.state; Touch(p);
		ASSERT(p.state = st)
	END Whole;

	PROCEDURE WholeKeepsSession* (p: Pipe);	(* proved: Touch writes no Session field *)
		VAR n: INTEGER; s: Session;
	BEGIN
		IF F.check THEN F.Requires((p # NIL) & (p.s # NIL)) END;
		s := p.s; n := s.lastId; Touch(p);
		ASSERT(s.lastId = n)
	END WholeKeepsSession;

	PROCEDURE CallHook (p: Pipe);
	BEGIN
		IF hook # NIL THEN hook(p) END
	END CallHook;

	PROCEDURE Unknown* (p: Pipe);	(* FAIL: a procedure variable may write anything *)
		VAR st: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(p # NIL) END;
		st := p.state; CallHook(p);
		ASSERT(p.state = st)
	END Unknown;

	PROCEDURE Framed (p: Pipe);	(* declared field frame covers the computed one *)
	BEGIN
		IF F.check THEN F.Requires(p # NIL); F.Modifies("p^.dead") END;
		p.dead := TRUE
	END Framed;

	PROCEDURE FramedBad (p: Pipe);	(* FAIL: modifies clause covers Pipe.state *)
	BEGIN
		IF F.check THEN F.Requires(p # NIL); F.Modifies("p^.dead") END;
		p.dead := TRUE; p.state := 0
	END FramedBad;

	PROCEDURE UseFramed* (p: Pipe);	(* proved: Framed keeps p.state *)
		VAR st: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(p # NIL) END;
		st := p.state; Framed(p);
		ASSERT(p.state = st);
		FramedBad(p)
	END UseFramed;

	PROCEDURE Loop* (p: Pipe; n: INTEGER);	(* proved: the loop frame holds Session fields only *)
		VAR i, st: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((p # NIL) & (p.s # NIL) & (0 <= p.s.rsNext) & (p.s.rsNext < LEN(p.s.rs))) END;
		st := p.state; i := 0;
		WHILE i < n DO
			IF F.check THEN F.Invariant((0 <= p.s.rsNext) & (p.s.rsNext < LEN(p.s.rs))) END;
			SendRst(p.s, i); INC(i)
		END;
		ASSERT(p.state = st)
	END Loop;

END TsFrames.
