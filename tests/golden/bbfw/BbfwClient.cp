MODULE BbfwClient;
(* TASK.md 16.6 stage 1, reduced self-contained test: clients of the BlackBox framework typestate
   (scripts/bbfw/instrument.py adds the exit checks 151/152; stubs/ is the spec).  Shapes from the
   active_bb audit, docs/findings/bbfw_typestate.md. *)
	IMPORT Files, Stores, Models, Views;

	PROCEDURE Balanced* (m: Models.Model; op: Stores.Operation); VAR obvK0, obvK1: INTEGER; obvF0, obvF1: BOOLEAN;
		VAR s: Stores.Operation;
	BEGIN obvF0 := FALSE; obvF1 := FALSE;
		IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvMods; obvF0 := TRUE END; Models.BeginModification(0, m);
		IF ~obvF1 & (m # NIL) THEN obvK1 := m.obvScripts; obvF1 := TRUE END; Models.BeginScript(m, "x", s);
		Models.EndScript(m, s);
		Models.EndModification(0, m)
	; ASSERT(~obvF0 OR (m = NIL) OR (m.obvMods = obvK0), 152); ASSERT(~obvF1 OR (m = NIL) OR (m.obvScripts = obvK1), 151); END Balanced;

	PROCEDURE CallInside* (m: Models.Model; op: Stores.Operation); VAR obvK0: INTEGER; obvF0: BOOLEAN;
	(* UNKNOWN: Models.Do has no frame, the counter of m is havocked (over-approximation, the frame gap) *)
		VAR s: Stores.Operation;
	BEGIN obvF0 := FALSE;
		IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvScripts; obvF0 := TRUE END; Models.BeginScript(m, "x", s);
		Models.Do(m, "y", op);
		Models.EndScript(m, s)
	; ASSERT(~obvF0 OR (m = NIL) OR (m.obvScripts = obvK0), 151); END CallInside;

	PROCEDURE Nested* (m: Models.Model; deep: BOOLEAN); VAR obvK0: INTEGER; obvF0: BOOLEAN;
		VAR s, t: Stores.Operation;
	BEGIN obvF0 := FALSE;
		IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvScripts; obvF0 := TRUE END; Models.BeginScript(m, "x", s);
		IF deep THEN IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvScripts; obvF0 := TRUE END; Models.BeginScript(m, "y", t); Models.EndScript(m, t) END;
		Models.EndScript(m, s)
	; ASSERT(~obvF0 OR (m = NIL) OR (m.obvScripts = obvK0), 151); END Nested;

	PROCEDURE BranchBegin* (m: Models.Model; a: BOOLEAN); VAR obvK0: INTEGER; obvF0: BOOLEAN;	(* Std/Folds.FlipNested shape: Begin in both branches *)
		VAR s: Stores.Operation;
	BEGIN obvF0 := FALSE;
		IF a THEN IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvScripts; obvF0 := TRUE END; Models.BeginScript(m, "x", s) ELSE IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvScripts; obvF0 := TRUE END; Models.BeginScript(m, "y", s) END;
		Models.EndScript(m, s)
	; ASSERT(~obvF0 OR (m = NIL) OR (m.obvScripts = obvK0), 151); END BranchBegin;

	PROCEDURE EarlyReturn* (m: Models.Model; err: BOOLEAN); VAR obvK0: INTEGER; obvF0: BOOLEAN;	(* FAIL 151: script left open *)
		VAR s: Stores.Operation;
	BEGIN obvF0 := FALSE;
		IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvScripts; obvF0 := TRUE END; Models.BeginScript(m, "x", s);
		IF err THEN ASSERT(~obvF0 OR (m = NIL) OR (m.obvScripts = obvK0), 151); RETURN END;
		Models.EndScript(m, s)
	; ASSERT(~obvF0 OR (m = NIL) OR (m.obvScripts = obvK0), 151); END EarlyReturn;

	PROCEDURE OneBranchEnd* (m: Models.Model; a: BOOLEAN); VAR obvK0: INTEGER; obvF0: BOOLEAN;	(* FAIL 152: modification closed on one branch *)
	BEGIN obvF0 := FALSE;
		IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvMods; obvF0 := TRUE END; Models.BeginModification(0, m);
		IF a THEN Models.EndModification(0, m) END
	; ASSERT(~obvF0 OR (m = NIL) OR (m.obvMods = obvK0), 152); END OneBranchEnd;

	PROCEDURE LoneEnd* (m: Models.Model; s: Stores.Operation);	(* FAIL: EndScript without BeginScript *)
	BEGIN
		Models.EndScript(m, s)
	END LoneEnd;

	PROCEDURE OtherModel* (m, n: Models.Model); VAR obvK0: INTEGER; obvF0: BOOLEAN;	(* FAIL 151: closed on another model (n may differ from m) *)
		VAR s: Stores.Operation;
	BEGIN obvF0 := FALSE;
		IF ~obvF0 & (m # NIL) THEN obvK0 := m.obvScripts; obvF0 := TRUE END; Models.BeginScript(m, "x", s);
		Models.EndScript(n, s)
	; ASSERT(~obvF0 OR (m = NIL) OR (m.obvScripts = obvK0), 151); END OtherModel;

	PROCEDURE ReadConnected* (f: Files.File; OUT x: INTEGER);
		VAR rd: Stores.Reader;
	BEGIN
		IF f # NIL THEN rd.ConnectTo(f); rd.ReadInt(x); rd.ConnectTo(NIL) END
	END ReadConnected;

	PROCEDURE ReadUnconnected* (VAR rd: Stores.Reader; OUT x: INTEGER);	(* FAIL: ReadInt before ConnectTo *)
	BEGIN
		rd.ReadInt(x)
	END ReadUnconnected;

	PROCEDURE ReadAfterClose* (f: Files.File; OUT x: INTEGER);	(* FAIL: ReadInt after ConnectTo(NIL) *)
		VAR rd: Stores.Reader;
	BEGIN
		IF f # NIL THEN rd.ConnectTo(f); rd.ConnectTo(NIL); rd.ReadInt(x) END
	END ReadAfterClose;

	PROCEDURE WriteConnected* (f: Files.File);
		VAR wr: Stores.Writer;
	BEGIN
		IF f # NIL THEN wr.ConnectTo(f); wr.WriteInt(1); wr.ConnectTo(NIL) END
	END WriteConnected;

	PROCEDURE ViewEarly* (v: Views.View; err: BOOLEAN); VAR obvK0: INTEGER; obvF0: BOOLEAN;	(* FAIL 153: Views script left open *)
		VAR s: Stores.Operation;
	BEGIN obvF0 := FALSE;
		IF ~obvF0 & (v # NIL) THEN obvK0 := v.obvScripts; obvF0 := TRUE END; Views.BeginScript(v, "x", s);
		IF err THEN ASSERT(~obvF0 OR (v = NIL) OR (v.obvScripts = obvK0), 153); RETURN END;
		Views.EndScript(v, s)
	; ASSERT(~obvF0 OR (v = NIL) OR (v.obvScripts = obvK0), 153); END ViewEarly;

END BbfwClient.
