MODULE CpHooks;
(* ADR 0012 п. 28–34. Hex: 8F1BBCDCH — INTEGER < 0 (DevCPS), a + 8F1BBCDCH переполняется при a < 0 —
	раньше «доказано». Call: hook(x) может менять g (процедура другого модуля зовёт обратно) — раньше
	ASSERT(g = 0, 60) после hook(x) «доказан». Fsw: [code]-процедура — вызов как импортной без контракта.
	Items: POINTER TO ARRAY OF Item (столбцы по полям).
	Текст после END CpHooks. не читается. *)

	IMPORT SYSTEM;

	TYPE
		Item = RECORD key, val: INTEGER END;
		Items = POINTER TO ARRAY OF Item;
		Hook = PROCEDURE (VAR x: INTEGER);

	VAR
		g*: INTEGER;
		hook*: Hook;
		a: ARRAY 4 OF INTEGER;

	PROCEDURE [code] Fsw (): INTEGER 0DFH, 0E0H;

	PROCEDURE Hex* (a: INTEGER): INTEGER;
		VAR f: INTEGER;
	BEGIN
		f := 8F1BBCDCH;
		ASSERT(f < 0, 60);
		RETURN a + 8F1BBCDCH
	END Hex;

	PROCEDURE Call*;
		VAR x: INTEGER;
	BEGIN
		g := 0; x := 0;
		IF hook # NIL THEN hook(x) END;
		ASSERT(g = 0, 60)
	END Call;

	PROCEDURE Fsw2* (): INTEGER;
		VAR s: INTEGER;
	BEGIN
		g := 1; s := Fsw();
		IF g = 1 THEN a[s] := 0 END;
		RETURN s
	END Fsw2;

	PROCEDURE Items0* (n: INTEGER): INTEGER;
		VAR it: Items; i: INTEGER;
	BEGIN
		IF (n < 1) OR (n > 100) THEN RETURN 0 END;
		NEW(it, n);
		it[0].val := 7; it[n - 1].key := 3;
		ASSERT(it[0].val = 7, 60);
		RETURN it[n].key
	END Items0;

END CpHooks.

Текст после конца модуля: HKEY_CLASSES_ROOT\Hooks ! ? 16THEN
