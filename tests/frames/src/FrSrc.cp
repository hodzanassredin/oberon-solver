MODULE FrSrc; IMPORT Formal;
(* Рамка modifies в аннотации через границу модуля: stubgen переносит её в заглушку, клиент (FrSrcUse) хавочит
	только заявленное. Исходник CP с аннотациями — только источник заглушки (verify --dialect cp их не принимает;
	в CP рамку своей процедуры проверяет Formal.Modifies, tests/frames/FormalFrame.cp). *)

	TYPE Node* = POINTER TO RECORD val*: INTEGER END;

	VAR hits-, misses-: INTEGER; secret: INTEGER;

	PROCEDURE Hit*;
	BEGIN
		IF Formal.check THEN Formal.Modifies("hits, secret") END;
		INC(hits); INC(secret)
	END Hit;

	PROCEDURE Set* (n: Node);
	BEGIN
		IF Formal.check THEN Formal.Modifies("n^.val") END;
		IF n # NIL THEN n.val := 0 END
	END Set;

	PROCEDURE Plain*;
	BEGIN
		INC(misses)
	END Plain;

END FrSrc.
