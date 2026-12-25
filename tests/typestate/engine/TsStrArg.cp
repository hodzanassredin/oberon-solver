MODULE TsStrArg;
(* CP: s$ for a value parameter of a named fixed array of CHAR (Stores.OpName shape): assignment compatibility rule 6
   (Language Report, App. A: Te is String, LEN(e) < LEN(v)); the copy holds the characters up to 0X, the rest is unknown *)

	TYPE Name = ARRAY 8 OF CHAR;

	PROCEDURE First (n: Name): CHAR;
	BEGIN
		RETURN n[0]
	END First;

	PROCEDURE Fourth (n: Name): CHAR;
	BEGIN
		RETURN n[3]
	END Fourth;

	PROCEDURE Fits* ;	(* proved: LEN(sh$) < 5 <= 8, the copy starts with sh[0] *)
		VAR sh: ARRAY 5 OF CHAR; c: CHAR;
	BEGIN
		sh := "abc"; c := First(sh$);
		ASSERT(c = "a")
	END Fits;

	PROCEDURE Literal* ;	(* string constants (ADR 0012 item 59) *)
		VAR c: CHAR;
	BEGIN
		c := First("xyz"); ASSERT(c = "x");
		c := First(""); ASSERT(c = 0X)
	END Literal;

	PROCEDURE MayNotFit* (VAR s: ARRAY OF CHAR);	(* FAIL: s$ may have 8 or more characters *)
		VAR c: CHAR;
	BEGIN
		c := First(s$)
	END MayNotFit;

	PROCEDURE TailUnknown* ;	(* FAIL: characters after 0X are not copied *)
		VAR sh: ARRAY 5 OF CHAR;
	BEGIN
		sh := "ab"; sh[3] := "z";
		ASSERT(Fourth(sh$) = "z")
	END TailUnknown;

END TsStrArg.
