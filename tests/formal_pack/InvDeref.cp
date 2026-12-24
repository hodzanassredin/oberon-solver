MODULE InvDeref;
	IMPORT Formal;
	TYPE R* = RECORD lo*, hi*: INTEGER; p*: P END; P* = POINTER TO RECORD n*: INTEGER END;
	VAR g: R; k: INTEGER; q: INTEGER;
	PROCEDURE RInv (VAR r: R); BEGIN ASSERT((r.p = NIL) OR (r.p^.n >= 0), 100) END RInv;
	PROCEDURE Set* (a: INTEGER); BEGIN g.lo := a; g.hi := a END Set;
END InvDeref.
