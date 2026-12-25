MODULE TsNilLocals;
(* --dialect cp: pointer and procedure-typed locals are NIL before the body (CP report 10.1; BlackBox DevCPC486
   AllocAndInitPtrs1/FindPtrs: also pointers and procedure fields inside local records and arrays of records/pointers);
   other locals are undefined *)

	TYPE
		P = POINTER TO RECORD x: INTEGER END;
		H = PROCEDURE (x: INTEGER);
		R = RECORD p: P; h: H; n: INTEGER END;

	PROCEDURE PtrNil*;
		VAR p: P;
	BEGIN
		ASSERT(p = NIL)
	END PtrNil;

	PROCEDURE ProcNil*;
		VAR h: H;
	BEGIN
		ASSERT(h = NIL)
	END ProcNil;

	PROCEDURE FieldNil*;
		VAR r: R;
	BEGIN
		ASSERT((r.p = NIL) & (r.h = NIL))
	END FieldNil;

	PROCEDURE ArrayNil* (i: INTEGER);
		VAR a: ARRAY 4 OF P; b: ARRAY 3 OF R;
	BEGIN
		IF (i >= 0) & (i < 3) THEN ASSERT((a[i] = NIL) & (b[i].p = NIL) & (b[i].h = NIL)) END
	END ArrayNil;

	PROCEDURE IntUndefined*;	(* FAIL: an INTEGER local is not initialized *)
		VAR n: INTEGER;
	BEGIN
		ASSERT(n = 0)
	END IntUndefined;

	PROCEDURE FieldUndefined*;	(* FAIL: r.n is not initialized *)
		VAR r: R;
	BEGIN
		ASSERT(r.n = 0)
	END FieldUndefined;

	PROCEDURE Reassigned* (q: P);	(* FAIL: NIL only before the body *)
		VAR p: P;
	BEGIN
		p := q;
		ASSERT(p = NIL)
	END Reassigned;

END TsNilLocals.
