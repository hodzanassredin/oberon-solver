MODULE TsGhost;
(* spec-only (ghost) fields of stubs, "ghost field T.f" in a stub (TASK.md 16.6; bbfw_typestate.md "frames"): only stub
   procedures whose contract names the field change it; a call of foreign code (stub without contract, method by
   contract, procedure variable) keeps it; a field frame of a stub (modifies: m^.len) havocs only that field *)
	IMPORT M := TsModels;

	TYPE Proc = PROCEDURE (m: M.Model);

	VAR hook: Proc;

	PROCEDURE CallInside* (m: M.Model);	(* proved: M.Do (no contract) keeps the counter *)
	BEGIN
		M.BeginScript(m); M.Do(m, 1); M.EndScript(m)
	END CallInside;

	PROCEDURE MethodInside* (m: M.Model);	(* proved: a method call by contract keeps the counter *)
		VAR n: INTEGER;
	BEGIN
		M.BeginScript(m);
		IF m # NIL THEN n := m.Length(); m.Delete(0, n) END;
		M.EndScript(m)
	END MethodInside;

	PROCEDURE HookInside* (m: M.Model);	(* proved: a procedure variable keeps the counter *)
	BEGIN
		M.BeginScript(m);
		IF hook # NIL THEN hook(m) END;
		M.EndScript(m)
	END HookInside;

	PROCEDURE FrameInside* (m: M.Model);	(* proved: Grow writes m.len only *)
	BEGIN
		M.BeginScript(m);
		IF m # NIL THEN M.Grow(m); ASSERT(m.len > 0) END;
		M.EndScript(m)
	END FrameInside;

	PROCEDURE LoopInside* (m: M.Model; n: INTEGER);	(* proved: the loop frame of M.Do leaves the counter *)
		VAR i: INTEGER;
	BEGIN
		M.BeginScript(m);
		i := 0; WHILE i < n DO ASSERT(TRUE); M.Do(m, i); INC(i) END;
		M.EndScript(m)
	END LoopInside;

	PROCEDURE Close (m: M.Model);	(* own code: calls a procedure that names the counter *)
	BEGIN
		M.EndScript(m)
	END Close;

	PROCEDURE OwnInside* (m: M.Model);	(* FAIL: Close may change the counter (precondition of EndScript) *)
	BEGIN
		M.BeginScript(m); Close(m); M.EndScript(m)
	END OwnInside;

	PROCEDURE LenUnknown* (m: M.Model);	(* FAIL: len is not ghost, M.Do may change it *)
		VAR l: INTEGER;
	BEGIN
		IF m # NIL THEN l := m.len; M.Do(m, 0); ASSERT(m.len = l) END
	END LenUnknown;

END TsGhost.
