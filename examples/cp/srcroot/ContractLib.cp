MODULE ContractLib; IMPORT Formal;
(* Модуль A примера «контракты только в исходнике» (TASK.md п. 11, ADR 0012 п. 58): контракты экспортных
	процедур — комментарий-аннотация и ASSERT с кодами BlackBox. bin/obv stubgen переносит их в заглушку
	DEFINITION, а bin/obv verify --src-root собирает её на лету для модулей, импортирующих этот (ContractUse). *)

	CONST max* = 100;

	PROCEDURE Clamp* (x: INTEGER): INTEGER;
		VAR r: INTEGER;
	BEGIN
		IF Formal.check THEN Formal.Ensures((0 <= Formal.ResultInt()) & (Formal.ResultInt() <= max)) END;
		IF x < 0 THEN r := 0 ELSIF x > max THEN r := max ELSE r := x END;
		RETURN r
	END Clamp;

	PROCEDURE Div* (a, b: INTEGER): INTEGER;
	BEGIN
		ASSERT(b > 0, 20);
		RETURN a DIV b
	END Div;

	PROCEDURE Inc* (VAR x: INTEGER);
	BEGIN
		ASSERT(x < max, 21);
		INC(x);
		ASSERT(x <= max, 60)
	END Inc;

END ContractLib.
