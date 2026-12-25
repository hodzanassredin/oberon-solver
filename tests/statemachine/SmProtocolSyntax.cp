MODULE SmProtocolSyntax;
(* Ошибка описания (код 2, TASK.md 16.2): протокол не читается — незакрытая скобка. *)

	IMPORT F := Formal;

BEGIN
	IF F.check THEN
		F.Protocol("Chan", "(Req ; Retry* ; (Resp | Busy)")
	END
END SmProtocolSyntax.
