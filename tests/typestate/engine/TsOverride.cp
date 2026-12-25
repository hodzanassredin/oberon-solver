MODULE TsOverride;
(* overrides of imported methods (TASK.md 16.6; bbfw_typestate.md "reader from the caller"): without an own contract
   the override inherits the contract of the stub method (pre assumed at entry, post an obligation, static calls
   check it); with an own contract it must refine the base one (behavioural subtyping, as for own types) *)
	IMPORT B := TsBase, F := Formal;

	TYPE
		View = POINTER TO RECORD (B.Store) n: INTEGER END;
		Neg = POINTER TO RECORD (B.Store) END;
		Strict = POINTER TO RECORD (B.Store) n: INTEGER END;
		Weak = POINTER TO RECORD (B.Store) END;

	PROCEDURE (v: View) Internalize (VAR rd: B.Reader);	(* proved: the reader is connected by the caller *)
	BEGIN
		rd.ReadInt(v.n)
	END Internalize;

	PROCEDURE (v: View) Count (): INTEGER;	(* proved: 0 <= n MOD 10 <= max *)
	BEGIN
		RETURN v.n MOD 10
	END Count;

	PROCEDURE (v: Neg) Count (): INTEGER;	(* FAIL: postcondition inherited from TsBase.Store_Count *)
	BEGIN
		RETURN -1
	END Count;

	PROCEDURE (v: Strict) Count (): INTEGER;	(* FAIL: own precondition is stronger than the base one *)
	BEGIN
		IF F.check THEN F.Requires(v.n > 0); F.Ensures(F.ResultInt() = 1) END;
		RETURN 1
	END Count;

	PROCEDURE (v: Weak) Count (): INTEGER;	(* proved: own contract refines the base one *)
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() = 0) END;
		RETURN 0
	END Count;

	PROCEDURE Load* (v: View; f: B.File);	(* FAIL: a static call checks the inherited precondition *)
		VAR rd: B.Reader;
	BEGIN
		IF F.check THEN F.Requires(v # NIL) END;
		v.Internalize(rd)
	END Load;

END TsOverride.
