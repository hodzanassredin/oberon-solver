MODULE TsReadOnly;
(* a field exported read-only (f-) of a stub type with "init field T.f: W" (TASK.md 16.6, bbfw_typestate.md stage 2):
   other modules cannot write it, its module writes it only while initializing (W); a call of foreign code (stub
   without contract, method by contract, method of the field's module) keeps it, a call of W or of a procedure
   variable does not; a read-only field without the declaration is havocked as before *)
	IMPORT M := TsModels, C := TsCtl;

	TYPE Proc = PROCEDURE (m: M.Model);

	VAR hook: Proc;

	PROCEDURE Stub* (c: C.Controller);	(* proved: M.Do keeps c.form *)
	BEGIN
		IF c # NIL THEN M.BeginScript(c.form); M.Do(c.form, 1); M.EndScript(c.form) END
	END Stub;

	PROCEDURE Method* (c: C.Controller);	(* proved: a method by contract keeps c.form *)
	BEGIN
		IF c # NIL THEN
			M.BeginScript(c.form);
			IF c.form # NIL THEN c.form.Delete(0, 0) END;
			M.EndScript(c.form)
		END
	END Method;

	PROCEDURE Loop* (c: C.Controller; n: INTEGER);	(* proved: the loop frame of a method by contract keeps c.form *)
		VAR i: INTEGER;
	BEGIN
		IF c # NIL THEN
			M.BeginScript(c.form);
			i := 0; WHILE i < n DO IF c.form # NIL THEN c.form.Delete(0, 0) END; INC(i) END;
			M.EndScript(c.form)
		END
	END Loop;

	PROCEDURE LoopWriter* (c: C.Controller; n: INTEGER);	(* FAIL: InitView2 in the loop writes form *)
		VAR i: INTEGER;
	BEGIN
		IF c # NIL THEN
			M.BeginScript(c.form);
			i := 0; WHILE i < n DO c.InitView2(NIL); INC(i) END;
			M.EndScript(c.form)
		END
	END LoopWriter;

	PROCEDURE OwnModule* (c: C.Controller);	(* proved: Focus and Select of the field's module are not writers *)
		VAR d: C.Controller;
	BEGIN
		IF c # NIL THEN M.BeginScript(c.form); d := C.Focus(); c.Select(1); M.EndScript(c.form) END
	END OwnModule;

	PROCEDURE Writer* (c: C.Controller; m: M.Model);	(* FAIL: InitView2 writes form *)
	BEGIN
		IF c # NIL THEN M.BeginScript(c.form); c.InitView2(m); M.EndScript(c.form) END
	END Writer;

	PROCEDURE Hook* (c: C.Controller);	(* FAIL: a procedure variable may be a writer *)
	BEGIN
		IF c # NIL THEN
			M.BeginScript(c.form);
			IF hook # NIL THEN hook(c.form) END;
			M.EndScript(c.form)
		END
	END Hook;

	PROCEDURE View* (c: C.Controller);	(* FAIL: view has no init declaration *)
	BEGIN
		IF c # NIL THEN
			M.BeginScript(c.view);
			IF c.view # NIL THEN c.view.Delete(0, 0) END;
			M.EndScript(c.view)
		END
	END View;

END TsReadOnly.
