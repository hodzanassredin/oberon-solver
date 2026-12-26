MODULE BbfwProps;
(* TASK.md 16.6 stage 3 (docs/findings/bbfw_undo.md): property message protocol on StdLinks (Std/Mod/Links.cp,
	active_bb main-obx).  Link.HandlePropMsg (PollMsg/SetMsg branches), PollProp, SetProp, DoChangeAttrOp and
	ChangeAttrOp.Do are copies; reduced: Properties.Insert prepends (the real one sorts by type), Views.Do runs the
	operation and records it as the last one of the sequencer (StdSequencer.Do), GetLinkPair is the field `pair`.
	Proved: polling does not change the view and reports its state (PollKeeps); setting goes through one undoable
	operation -- undo after set gives the view back (SetUndo); poll -> set of the polled value -> the view is the
	same (PollSet).  Broken twin: SetDirect writes the view without an operation, undo does not restore (FAIL). *)
	IMPORT F := Formal;

	CONST
		kind = 0; cmd = 1; close = 2;

	TYPE
		Chars = POINTER TO ARRAY OF CHAR;
		View = POINTER TO ABSTRACT RECORD END;
		Operation = POINTER TO ABSTRACT RECORD END;
		Property = POINTER TO ABSTRACT RECORD next: Property; known, readOnly, valid: SET END;
		Message = ABSTRACT RECORD END;
		PollMsg = RECORD (Message) prop: Property END;
		SetMsg = RECORD (Message) old, prop: Property END;

		Link = POINTER TO RECORD (View) leftSide: BOOLEAN; cmd: Chars; close: INTEGER; pair: Link END;
		Prop = POINTER TO RECORD (Property) cmd: Chars; link: BOOLEAN; close: INTEGER END;
		ChangeAttrOp = POINTER TO RECORD (Operation) v: View; cmd: Chars; close: INTEGER; valid: SET END;

	VAR last: ChangeAttrOp;	(* StdSequencer: the operation Views.Do recorded last (static type: the call runs its body) *)

	PROCEDURE (op: Operation) Do, NEW, ABSTRACT;
	PROCEDURE (v: View) HandlePropMsg (VAR msg: Message), NEW, ABSTRACT;

	PROCEDURE Insert (VAR list: Property; x: Property);
	BEGIN
		IF F.check THEN F.Requires(x # NIL) END;
		x.next := list; list := x
	END Insert;

	PROCEDURE (op: ChangeAttrOp) Do;
		VAR v: View; s: Chars; c: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((op.v # NIL) & (op.v IS Link)) END;
		v := op.v;
		WITH
		| v: Link DO
			IF cmd IN op.valid THEN s := op.cmd; op.cmd := v.cmd; v.cmd := s END;
			IF close IN op.valid THEN c := op.close; op.close := v.close; v.close := c END
		END
	END Do;

	(* Views.Do: StdSequencer.Do runs the operation and records it *)
	PROCEDURE ViewsDo (v: View; op: ChangeAttrOp);
	BEGIN
		IF F.check THEN F.Requires((op # NIL) & (op.v # NIL) & (op.v IS Link)) END;
		op.Do; last := op
	END ViewsDo;

	PROCEDURE DoChangeAttrOp (v: View; s: Chars; c: INTEGER; valid: SET);
		VAR op: ChangeAttrOp;
	BEGIN
		IF F.check THEN F.Requires((v # NIL) & (v IS Link)) END;
		NEW(op); op.v := v; op.valid := valid;
		IF close IN valid THEN op.close := c END;
		IF cmd IN valid THEN op.cmd := s END;	(* real: NEW(op.cmd, LEN(s)+1); op.cmd^ := s$ -- a copy *)
		ViewsDo(v, op)
	END DoChangeAttrOp;

	PROCEDURE SetProp (v: View; msg: SetMsg);
		VAR p: Property;
	BEGIN
		IF F.check THEN F.Requires((v # NIL) & (v IS Link)) END;
		p := msg.prop;
		IF p # NIL THEN	(* real: WHILE p # NIL ... p := p.next; one property here *)
			WITH p: Prop DO
				IF (cmd IN p.valid) OR (close IN p.valid) THEN DoChangeAttrOp(v, p.cmd, p.close, p.valid) END
			ELSE
			END
		END
	END SetProp;

	PROCEDURE PollProp (v: View; VAR msg: PollMsg);
		VAR p: Prop;
	BEGIN
		NEW(p);
		WITH v: Link DO
			p.known := {kind, cmd, close};
			p.link := TRUE;
			p.cmd := v.cmd;
			p.close := v.close
		ELSE
		END;
		p.valid := p.known;
		Insert(msg.prop, p)
	END PollProp;

	PROCEDURE (v: Link) HandlePropMsg (VAR msg: Message);
	BEGIN
		WITH msg: PollMsg DO
			IF v.leftSide THEN PollProp(v, msg)
			ELSIF v.pair # NIL THEN PollProp(v.pair, msg)
			END
		| msg: SetMsg DO
			IF v.leftSide THEN SetProp(v, msg)
			ELSIF v.pair # NIL THEN SetProp(v.pair, msg)
			END
		ELSE
		END
	END HandlePropMsg;

	PROCEDURE PollKeeps* (v: Link);
		VAR msg: PollMsg; s: Chars; c: INTEGER; b: BOOLEAN;
	BEGIN
		ASSERT((v # NIL) & v.leftSide, 20);
		s := v.cmd; c := v.close; b := v.leftSide;
		msg.prop := NIL;
		v.HandlePropMsg(msg);
		ASSERT((v.cmd = s) & (v.close = c) & (v.leftSide = b), 100);
		ASSERT((msg.prop # NIL) & (msg.prop IS Prop), 101);
		ASSERT((msg.prop(Prop).cmd = s) & (msg.prop(Prop).close = c), 102)
	END PollKeeps;

	PROCEDURE SetUndo* (v: Link; p: Prop);
		VAR msg: SetMsg; s: Chars; c: INTEGER;
	BEGIN
		ASSERT((v # NIL) & v.leftSide & (p # NIL) & (cmd IN p.valid), 20);
		s := v.cmd; c := v.close;
		msg.old := NIL; msg.prop := p;
		v.HandlePropMsg(msg);
		ASSERT(v.cmd = p.cmd, 100);
		last.Do;
		ASSERT((v.cmd = s) & (v.close = c), 101)
	END SetUndo;

	PROCEDURE PollSet* (v: Link);
		VAR poll: PollMsg; set: SetMsg; s: Chars; c: INTEGER;
	BEGIN
		ASSERT((v # NIL) & v.leftSide, 20);
		s := v.cmd; c := v.close;
		poll.prop := NIL;
		v.HandlePropMsg(poll);
		set.old := NIL; set.prop := poll.prop;
		v.HandlePropMsg(set);
		ASSERT((v.cmd = s) & (v.close = c), 100)
	END PollSet;

	(* broken twin: the view written directly, no operation recorded -- undo cannot give it back *)
	PROCEDURE SetDirect (v: Link; p: Prop);
	BEGIN
		IF F.check THEN F.Requires((v # NIL) & (p # NIL)) END;
		v.cmd := p.cmd; v.close := p.close
	END SetDirect;

	PROCEDURE SetDirectUndo* (v: Link; p: Prop);
		VAR s: Chars;
	BEGIN
		ASSERT((v # NIL) & (p # NIL) & (last # NIL) & (last.v # NIL) & (last.v IS Link), 20);
		s := v.cmd;
		SetDirect(v, p);
		last.Do;
		ASSERT(v.cmd = s, 110)
	END SetDirectUndo;

END BbfwProps.
