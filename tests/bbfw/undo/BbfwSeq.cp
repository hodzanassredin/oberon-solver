MODULE BbfwSeq;
(* TASK.md 16.6 stage 3 (docs/findings/bbfw_undo.md): undo/redo of StdSequencer (Std/Mod/Windows.cp, active_bb
	main-obx).  Undo, Redo, Push, Pop, Dirty, SetDirty and the procedure Do are copies (Reset by trapEra and
	Neutralize left out: no trap in between, Neutralize is a broadcast).  An operation is abstracted by its effect on
	the model: Op.Do swaps the model state `val` it changes with its undo state `old` (what every concrete Do of
	BbfwUndo does, there proved).  Proved: Undo; Redo and Redo; Undo give back the stacks, the model and -- with
	modLevel > 0 -- the dirty level.  FAIL (BlackBox finding): Undo past the save point (modLevel = 0) leaves the
	document clean although it differs from the saved file (UndoPastSave), and Redo back to the saved state makes it
	dirty (RedoToSave). *)
	IMPORT F := Formal;

	TYPE
		Operation = POINTER TO RECORD val, old: INTEGER END;
		OpElem = POINTER TO RECORD
			next: OpElem;
			op: Operation;
			invisible, transparent: BOOLEAN
		END;
		StdSequencer = POINTER TO RECORD
			undo, redo: OpElem;
			modLevel: INTEGER;
			entryLevel: INTEGER
		END;

	PROCEDURE (op: Operation) Do, NEW;
		VAR v: INTEGER;
	BEGIN
		v := op.val; op.val := op.old; op.old := v
	END Do;

	PROCEDURE Push (VAR list, e: OpElem);
	BEGIN
		e.next := list; list := e
	END Push;

	PROCEDURE Pop (VAR list, e: OpElem);
	BEGIN
		e := list; list := list.next
	END Pop;

	PROCEDURE Do (s: StdSequencer; op: Operation);
	BEGIN
		INC(s.entryLevel);
		op.Do;
		DEC(s.entryLevel)
	END Do;

	PROCEDURE (s: StdSequencer) Dirty (): BOOLEAN, NEW;
	BEGIN
		RETURN s.modLevel > 0
	END Dirty;

	PROCEDURE (s: StdSequencer) SetDirty (dirty: BOOLEAN), NEW;
	BEGIN
		IF dirty THEN INC(s.modLevel) ELSE s.modLevel := 0 END
	END SetDirty;

	PROCEDURE (s: StdSequencer) Undo, NEW;
		VAR e: OpElem;
	BEGIN
		IF s.undo # NIL THEN
			REPEAT
				Pop(s.undo, e); Do(s, e.op); Push(s.redo, e)
			UNTIL ~e.invisible OR (s.undo = NIL);
			IF ~e.transparent THEN
				IF s.modLevel > 0 THEN DEC(s.modLevel) END
			END
		END
	END Undo;

	PROCEDURE (s: StdSequencer) Redo, NEW;
		VAR e: OpElem;
	BEGIN
		IF s.redo # NIL THEN
			Pop(s.redo, e); Do(s, e.op); Push(s.undo, e);
			WHILE (s.redo # NIL) & s.redo.invisible DO
				Pop(s.redo, e); Do(s, e.op); Push(s.undo, e)
			END;
			IF ~e.transparent THEN
				INC(s.modLevel)
			END
		END
	END Redo;

	(* one visible, opaque entry on top of each stack; the entry below the top of redo (if any) is visible --
		what Undo of a visible entry leaves for Redo *)
	PROCEDURE UndoRedo* (s: StdSequencer);
		VAR u, r, e: OpElem; val, old, lev: INTEGER;
	BEGIN
		ASSERT((s # NIL) & (s.undo # NIL) & (s.undo.op # NIL) & ~s.undo.invisible & ~s.undo.transparent
			& (s.undo # s.redo) & ((s.redo = NIL) OR ~s.redo.invisible)
			& (s.entryLevel >= 0) & (s.entryLevel < 7FFFFFFFH) & (s.modLevel > 0), 20);
		e := s.undo; u := e.next; r := s.redo; val := e.op.val; old := e.op.old; lev := s.modLevel;
		s.Undo; s.Redo;
		ASSERT((s.undo = e) & (e.next = u) & (s.redo = r), 100);
		ASSERT((e.op.val = val) & (e.op.old = old), 101);
		ASSERT(s.modLevel = lev, 102)
	END UndoRedo;

	PROCEDURE RedoUndo* (s: StdSequencer);
		VAR u, r, e: OpElem; val, old, lev: INTEGER;
	BEGIN
		ASSERT((s # NIL) & (s.redo # NIL) & (s.redo.op # NIL) & ~s.redo.invisible & ~s.redo.transparent
			& (s.undo # s.redo) & ((s.redo.next = NIL) OR ~s.redo.next.invisible)
			& (s.entryLevel >= 0) & (s.entryLevel < 7FFFFFFFH) & (s.modLevel >= 0) & (s.modLevel < 7FFFFFFFH), 20);
		e := s.redo; r := e.next; u := s.undo; val := e.op.val; old := e.op.old; lev := s.modLevel;
		s.Redo; s.Undo;
		ASSERT((s.redo = e) & (e.next = r) & (s.undo = u), 100);
		ASSERT((e.op.val = val) & (e.op.old = old), 101);
		ASSERT(s.modLevel = lev, 102)
	END RedoUndo;

	(* the document is saved (SetDirty(FALSE), Std/Mod/Cmds.cp SaveWindow; the undo stack is kept unless
		clearSeqOnSave), then the last edit is undone: the window content differs from the file, yet Dirty() is
		FALSE -- closing the window asks nothing and the undo is lost silently *)
	PROCEDURE UndoPastSave* (s: StdSequencer);
	BEGIN
		ASSERT((s # NIL) & (s.undo # NIL) & (s.undo.op # NIL) & ~s.undo.invisible & ~s.undo.transparent
			& (s.undo # s.redo) & (s.entryLevel >= 0) & (s.entryLevel < 7FFFFFFFH), 20);
		s.SetDirty(FALSE);
		s.Undo;
		ASSERT(s.Dirty(), 110)
	END UndoPastSave;

	(* ... and Redo back to the saved state: the content equals the file, yet Dirty() is TRUE *)
	PROCEDURE RedoToSave* (s: StdSequencer);
	BEGIN
		ASSERT((s # NIL) & (s.undo # NIL) & (s.undo.op # NIL) & ~s.undo.invisible & ~s.undo.transparent
			& (s.undo # s.redo) & ((s.redo = NIL) OR ~s.redo.invisible)
			& (s.entryLevel >= 0) & (s.entryLevel < 7FFFFFFFH), 20);
		s.SetDirty(FALSE);
		s.Undo; s.Redo;
		ASSERT(~s.Dirty(), 111)
	END RedoToSave;

END BbfwSeq.
