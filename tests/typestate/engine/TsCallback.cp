MODULE TsCallback;
(* a module variable as the receiver of a method by contract between Begin and End (Std/Log.Clear, TASK.md 16.6):
   the pointer receiver is a value parameter, so the call does not write the variable; a callback from foreign code
   reaches only exported, escaping and method procedures, so a variable written only by procedures of the module
   body (Init) keeps its value; one written by an exported procedure may change *)
	IMPORT M := TsModels;

	VAR text, other: M.Model;

	PROCEDURE Clear*;	(* proved: text is written only by Init (body only) *)
	BEGIN
		M.BeginScript(text);
		IF text # NIL THEN text.Delete(0, 0) END;
		M.EndScript(text)
	END Clear;

	PROCEDURE SetOther* (m: M.Model);
	BEGIN
		other := m
	END SetOther;

	PROCEDURE ClearOther*;	(* FAIL: a callback may call SetOther, the EndScript is on another model *)
	BEGIN
		M.BeginScript(other);
		IF other # NIL THEN other.Delete(0, 0) END;
		M.EndScript(other)
	END ClearOther;

	PROCEDURE Init;
	BEGIN
		text := NIL
	END Init;

BEGIN
	Init
END TsCallback.
