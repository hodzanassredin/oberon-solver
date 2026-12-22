MODULE Obv_devMap;
(** Тесты ObvMap. *)

	IMPORT Strings, UnitAssert, ObvMap;

	TYPE
		Box = POINTER TO RECORD v: INTEGER END;

	PROCEDURE Name (i: INTEGER; OUT s: ARRAY OF CHAR);
		VAR t: ARRAY 16 OF CHAR;
	BEGIN
		Strings.IntToString(i, t); s := "k" + t
	END Name;

	PROCEDURE TestPutGet*;
		VAR m: ObvMap.Map; b: Box; x: LONGINT;
	BEGIN
		m := ObvMap.New(); NEW(b); b.v := 7;
		m.Put("x", b); m.PutInt("n", 42);
		UnitAssert.True(m.Get("x") = b, "Get");
		UnitAssert.True(m.Get("y") = NIL, "нет ключа");
		UnitAssert.True(m.GetInt("n", x) & (x = 42), "GetInt");
		UnitAssert.True(~m.GetInt("z", x), "GetInt: нет ключа");
		m.PutInt("n", 43);
		UnitAssert.True(m.GetInt("n", x) & (x = 43), "перезапись");
		UnitAssert.EqualInt(2, m.Count(), "Count")
	END TestPutGet;

	PROCEDURE TestManyKeysKeepOrder*;
		VAR m: ObvMap.Map; i, seen: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; s: ARRAY 16 OF CHAR; ok: BOOLEAN;
	BEGIN
		m := ObvMap.New();
		FOR i := 0 TO 4999 DO Name(i, s); m.PutInt(s, i) END;
		FOR i := 0 TO 4999 BY 2 DO Name(i, s); ok := m.Delete(s) END;
		UnitAssert.EqualInt(2500, m.Count(), "после удаления");
		FOR i := 5000 TO 5999 DO Name(i, s); m.PutInt(s, i) END;
		ok := TRUE; seen := 0;
		FOR i := 0 TO m.Slots() - 1 DO
			IF m.At(i, k, v, x) THEN
				Name(SHORT(x), s);
				IF (k^ # s) OR ((x < 5000) & ~ODD(x)) THEN ok := FALSE END;
				INC(seen)
			END
		END;
		UnitAssert.EqualInt(3500, seen, "обход видит живые записи");
		UnitAssert.True(ok, "ключ соответствует значению, удалённых нет");
		Name(4999, s); UnitAssert.True(m.Has(s), "Has");
		Name(4998, s); UnitAssert.True(~m.Has(s), "удалён");
		UnitAssert.True(~m.Delete(s), "повторное удаление")
	END TestManyKeysKeepOrder;

	PROCEDURE TestInsertionOrder*;
		VAR m: ObvMap.Map; k: ObvMap.Key; v: ANYPTR; x: LONGINT; r: ARRAY 64 OF CHAR; i: INTEGER;
	BEGIN
		m := ObvMap.New();
		m.PutInt("zeta", 1); m.PutInt("alpha", 2); m.PutInt("mid", 3); m.PutInt("alpha", 4);
		r := "";
		FOR i := 0 TO m.Slots() - 1 DO IF m.At(i, k, v, x) THEN r := r + k^ + " " END END;
		UnitAssert.EqualStr("zeta alpha mid ", r, "порядок вставки, перезапись не двигает")
	END TestInsertionOrder;

END Obv_devMap.
