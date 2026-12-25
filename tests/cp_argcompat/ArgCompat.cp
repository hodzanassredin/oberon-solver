MODULE ArgCompat;
(* Совместимость параметров CP (Language Report, Appendix A; docs/findings/sweep_2026-12-25.md, «argument type»):
	строка GUID -> COM.GUID; строка -> параметр-значение ARRAY n OF CHAR (LEN(s) < n); неявное разыменование указателя
	на месте параметра-записи и параметра-массива (8.1); массив и строковая константа -> POINTER TO ARRAY (неявный адрес,
	привязки C); равные типы POINTER TO ARRAY OF E (общая карта кучи). VAR-аргумент f()[i] (элемент за указателем-
	результатом, CtlC.VarRefInt(par[1])[0]) — пропуск одной процедуры, не ошибка модуля. Результат-указатель функции
	на месте параметра-массива — разыменование (FuncDerefBad: результат может быть NIL); целое в параметр REAL. *Ok — доказаны, *Bad — нет, Skip* — пропущены *)
	IMPORT Lib := ArgLib;

	TYPE
		Model = POINTER TO RECORD data: POINTER TO ARRAY OF BYTE END;
		MyView = POINTER TO RECORD (Lib.View) n: INTEGER END;

	VAR glob: ARRAY 8 OF SHORTCHAR;

	PROCEDURE GuidOk* (): BOOLEAN;
	BEGIN
		RETURN Lib.IsObj("{000209E1-0000-0000-C000-000000000046}")
	END GuidOk;

	PROCEDURE SkipNotGuid* (): BOOLEAN;
	BEGIN
		RETURN Lib.IsObj("{000209E1-0000-0000-C000-00000000004}")
	END SkipNotGuid;

	PROCEDURE Pad (n: Lib.Name): INTEGER;
	BEGIN
		ASSERT(LEN(n) = 16);
		RETURN ORD(n[0])
	END Pad;

	PROCEDURE PadOk* ();
		VAR i: INTEGER;
	BEGIN
		Lib.Named(""); Lib.Named("fifteen chars..");
		i := Pad("ab"); ASSERT(i = ORD("a"))
	END PadOk;

	PROCEDURE PadBad* ();
		VAR i: INTEGER;
	BEGIN
		i := Pad("ab"); ASSERT(i = ORD("b"))
	END PadBad;

	PROCEDURE SkipTooLong* ();
	BEGIN
		Lib.Named("sixteen chars...")
	END SkipTooLong;

	PROCEDURE Clear (VAR b: ARRAY OF BYTE);
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO LEN(b) - 1 DO b[i] := 0 END
	END Clear;

	PROCEDURE DerefOk* (v: MyView; m: Model): BOOLEAN;
	BEGIN
		IF (m # NIL) & (m.data # NIL) THEN Clear(m.data) END;
		RETURN (v # NIL) & Lib.Is(v, "ArgCompat.MyView")
	END DerefOk;

	PROCEDURE DerefBad* (v: MyView): BOOLEAN;
	BEGIN
		RETURN Lib.Is(v, "ArgCompat.MyView")
	END DerefBad;

	PROCEDURE AdrOk* ();
		VAR s: ARRAY 4 OF SHORTCHAR;
	BEGIN
		Lib.Fill("lit"); Lib.Fill(0AX);
		s := "ab"; Lib.Fill(s); glob[0] := "x"; Lib.Fill(glob)
	END AdrOk;

	PROCEDURE AdrBad* ();
		VAR s: ARRAY 4 OF SHORTCHAR;
	BEGIN
		s := "ab"; Lib.Fill(s);
		ASSERT(s[0] = "a")
	END AdrBad;

	PROCEDURE FillGlob;
	BEGIN
		Lib.Fill(glob)
	END FillGlob;

	PROCEDURE AdrGlobBad* ();
	BEGIN
		glob[0] := "x"; FillGlob;
		ASSERT(glob[0] = "x")
	END AdrGlobBad;

	PROCEDURE Prepare (len: INTEGER; data: POINTER TO ARRAY OF BYTE);
	BEGIN
		IF (data # NIL) & (len > 0) & (len <= LEN(data)) THEN data[0] := 1 END
	END Prepare;

	PROCEDURE PtrEqOk* (m: Model);
	BEGIN
		IF (m # NIL) & (m.data # NIL) THEN Prepare(LEN(m.data), m.data); Lib.Use(m.data) END
	END PtrEqOk;

	PROCEDURE PtrAliasBad* (m: Model; b: Lib.Bytes);
	BEGIN
		IF (m # NIL) & (b # NIL) & (LEN(b) > 0) THEN
			m.data := b; b[0] := 7; m.data[0] := 8;
			ASSERT(b[0] = 7)
		END
	END PtrAliasBad;

	PROCEDURE SkipCallVar* ();
	BEGIN
		Lib.SetByte(Lib.Ref()[0])
	END SkipCallVar;

	PROCEDURE FuncDerefBad* (): INTEGER;
	BEGIN
		RETURN Lib.Len(Lib.NewStr())
	END FuncDerefBad;

	PROCEDURE RealOk* ();
		VAR i: INTEGER;
	BEGIN
		i := 3; Lib.Scale(i); Lib.Scale(2)
	END RealOk;

END ArgCompat.
