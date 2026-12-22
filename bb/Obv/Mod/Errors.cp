MODULE ObvErrors;
(** Ошибки для пользователя (errors.py): вид, сообщение, позиция.
	Исключений в CP нет: процедуры возвращают первую ошибку через OUT err,
	как Python поднимает первое исключение. line = 0 — без позиции. *)

	IMPORT ObvStr;

	CONST
		verifier* = 0; lexer* = 1; parse* = 2; semantic* = 3; solver* = 4; instrumentation* = 5;
		internal* = 9;	(* TypeError Python: конструкция не поддержана печатью и т. п. *)

	TYPE
		Error* = POINTER TO RECORD
			kind-: INTEGER;
			msg-: ObvStr.Str;
			line-, col-: INTEGER
		END;

	PROCEDURE New* (kind: INTEGER; msg: ObvStr.Str; line, col: INTEGER): Error;
		VAR e: Error;
	BEGIN
		ASSERT(msg # NIL, 20);
		NEW(e); e.kind := kind; e.msg := msg; e.line := line; e.col := col;
		RETURN e
	END New;

	PROCEDURE NewS* (kind: INTEGER; IN msg: ARRAY OF CHAR; line, col: INTEGER): Error;
	BEGIN
		RETURN New(kind, ObvStr.New(msg), line, col)
	END NewS;

	PROCEDURE Format* (e: Error; b: ObvStr.Builder);
	(** «L:C: error: msg» или «error: msg», как CLI Python без имени файла. *)
	BEGIN
		ASSERT((e # NIL) & (b # NIL), 20);
		IF e.line # 0 THEN b.Int(e.line); b.Char(":"); b.Int(e.col); b.Add(": ") END;
		b.Add("error: "); b.AddStr(e.msg)
	END Format;

END ObvErrors.
