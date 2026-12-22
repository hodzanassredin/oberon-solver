MODULE Obv_devBuf;
(** Тесты ObvBuf. *)

	IMPORT UnitAssert, ObvBuf;

	PROCEDURE TestGrowAndContent*;
		VAR b: ObvBuf.Buffer; i: INTEGER; s: ARRAY 8 OF CHAR;
	BEGIN
		b := ObvBuf.New();
		FOR i := 0 TO 9999 DO b.AddChar(SHORT(CHR(ORD("a") + i MOD 26))) END;
		UnitAssert.EqualInt(10000, b.len, "длина после 10000 добавлений");
		UnitAssert.True(b.data[b.len] = 0X, "за данными 0X");
		UnitAssert.True(b.data[26] = "a", "содержимое не испорчено ростом");
		b.Truncate(3); b.GetString(s);
		UnitAssert.EqualStr("abc", s, "Truncate")
	END TestGrowAndContent;

	PROCEDURE TestIntAndFind*;
		VAR b: ObvBuf.Buffer; s: ARRAY 64 OF CHAR;
	BEGIN
		b := ObvBuf.New();
		b.AddShort("(assert (< x "); b.AddInt(-42); b.AddShort("))"); b.AddLn;
		b.AddInt(MIN(LONGINT));
		b.GetString(s);
		UnitAssert.EqualStr("(assert (< x -42))" + 0AX + "-9223372036854775808", s, "AddInt");
		UnitAssert.EqualInt(11, b.Find("x", 0), "Find");
		UnitAssert.EqualInt(-1, b.Find("y", 0), "Find: нет");
		UnitAssert.EqualInt(-1, b.Find("x", 12), "Find: после позиции")
	END TestIntAndFind;

	PROCEDURE TestUtf8RoundTrip*;
		VAR b: ObvBuf.Buffer; s: ARRAY 32 OF CHAR;
	BEGIN
		b := ObvBuf.New();
		b.AddString("Лемма ∀x");
		UnitAssert.EqualInt(15, b.len, "байты UTF-8: 5*2 + 1 + 3 + 1");
		b.GetString(s);
		UnitAssert.EqualStr("Лемма ∀x", s, "обратно в CHAR")
	END TestUtf8RoundTrip;

	PROCEDURE TestEquals*;
		VAR b: ObvBuf.Buffer;
	BEGIN
		b := ObvBuf.New();
		UnitAssert.True(b.Equals(""), "пустой");
		b.AddShort("sat");
		UnitAssert.True(b.Equals("sat"), "равно");
		UnitAssert.True(~b.Equals("sa"), "короче");
		UnitAssert.True(~b.Equals("unsat"), "другое")
	END TestEquals;

END Obv_devBuf.
