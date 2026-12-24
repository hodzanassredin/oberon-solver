MODULE FormalGhostBad;
(* Призрачная переменная (цель присваивания в IF Formal.check) не должна влиять на программу: код вне блоков
	её читает — ошибка разбора контрактов (ObvFormal), а не верификации. *)

	IMPORT Formal;

	PROCEDURE Twice* (x: INTEGER): INTEGER;
		VAR x0: Formal.GInt;
	BEGIN
		IF Formal.check THEN x0 := x END;
		RETURN x0 + x0
	END Twice;

END FormalGhostBad.
