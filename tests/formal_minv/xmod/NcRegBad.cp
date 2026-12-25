MODULE NcRegBad;
(* Formal.NoCallback не доказан: OnTrap сразу зовёт обработчик, Twice — через свою Fire (сохранённые), Ext —
	импортную процедуру без nocallback (TrapReg.OnTrap): 3 FAIL «nocallback». *)

	IMPORT F := Formal, R := TrapReg;

	TYPE Hook* = PROCEDURE;

	VAR last: Hook;

	PROCEDURE Fire;
	BEGIN
		IF last # NIL THEN last END
	END Fire;

	PROCEDURE OnTrap* (h: Hook);
	BEGIN
		IF F.check THEN F.NoCallback END;
		last := h; IF h # NIL THEN h END
	END OnTrap;

	PROCEDURE Twice* (h: Hook);
	BEGIN
		IF F.check THEN F.NoCallback END;
		last := h; Fire
	END Twice;

	PROCEDURE Ext* (h: R.Hook);
	BEGIN
		IF F.check THEN F.NoCallback END;
		R.OnTrap(h)
	END Ext;

END NcRegBad.
