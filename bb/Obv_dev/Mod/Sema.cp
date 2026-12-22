MODULE Obv_devSema;
(** Тесты семантики M3: ObvTypes, ObvSemCore, ObvSema, ObvSemDump, ObvPure.
	Сверка с Python на всех случаях — tests/test_bb.py (эталоны
	tests/golden/semantics); здесь — отдельные свойства на коротких текстах. *)

	IMPORT UnitAssert, ObvStr, ObvMap, A := ObvAst, T := ObvTypes, C := ObvSemCore, ObvCli;

	CONST lf = 0AX;

	PROCEDURE Check (IN src: ARRAY OF CHAR; pure: BOOLEAN; OUT st: INTEGER): ObvStr.Str;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder();
		st := ObvCli.CheckSource(ObvStr.New(src), A.NewNames(), A.NewNames(), pure, b);
		RETURN b.Done()
	END Check;

	PROCEDURE Has (s: ObvStr.Str; IN part: ARRAY OF CHAR): BOOLEAN;
		VAR i, j: INTEGER;
	BEGIN
		i := 0;
		WHILE s[i] # 0X DO
			j := 0; WHILE (part[j] # 0X) & (s[i + j] = part[j]) DO INC(j) END;
			IF part[j] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END Has;

	PROCEDURE TestTypeRefs*;
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); T.Ref(T.intT, b);
		UnitAssert.EqualStr("INTEGER", b.Done()^, "имя примитива");
		UnitAssert.True(T.SameType(T.intT, T.intT), "INTEGER = INTEGER");
		UnitAssert.True(~T.SameType(T.intT, T.boolT), "INTEGER # BOOLEAN")
	END TestTypeRefs;

	PROCEDURE TestSortedKeys*;
		VAR s: ObvMap.Map; n: A.Names;
	BEGIN
		s := C.NewSet(); C.Incl(s, ObvStr.New("b")); C.Incl(s, ObvStr.New("a")); C.Incl(s, ObvStr.New("c"));
		n := C.SortedKeys(s);
		UnitAssert.EqualInt(3, n.len, "три ключа");
		UnitAssert.EqualStr("a", n.Get(0)^, "по возрастанию");
		UnitAssert.EqualStr("c", n.Get(2)^, "последний")
	END TestSortedKeys;

	PROCEDURE TestDumpContract*;
		VAR s: ObvStr.Str; st: INTEGER;
	BEGIN
		s := Check("MODULE M; VAR g: INTEGER;" + lf
			+ "PROCEDURE P*(x: INTEGER): INTEGER;" + lf
			+ "(*@ requires: x > 0" + lf + "    ensures: result = x + g *)" + lf
			+ "BEGIN g := 1; RETURN x + g END P;" + lf + "END M.", FALSE, st);
		UnitAssert.EqualInt(0, st, "без ошибок");
		UnitAssert.True(Has(s, "proc P [exported] [entry]"), "флаги");
		UnitAssert.True(Has(s, "  requires: (x > 0)"), "requires");
		UnitAssert.True(Has(s, "  ensures: (result = (x + g))"), "ensures");
		UnitAssert.True(Has(s, "  modifies: g"), "эффекты")
	END TestDumpContract;

	PROCEDURE TestSemanticError*;
		VAR s: ObvStr.Str; st: INTEGER;
	BEGIN
		s := Check("MODULE M; VAR n, n: INTEGER; END M.", FALSE, st);
		UnitAssert.EqualInt(1, st, "ошибка");
		UnitAssert.EqualStr("1:18: error: duplicate declaration of 'n' in this scope" + lf, s^, "позиция и текст")
	END TestSemanticError;

	PROCEDURE TestPure*;
		VAR s: ObvStr.Str; st: INTEGER;
	BEGIN
		s := Check("MODULE M;" + lf
			+ "PROCEDURE Inc*(VAR x: INTEGER);" + lf
			+ "  VAR x0: INTEGER;" + lf
			+ "BEGIN ASSERT(x >= 0); x0 := x; x := x + 1; ASSERT(x = x0 + 1) END Inc;" + lf + "END M.", TRUE, st);
		UnitAssert.EqualInt(0, st, "без ошибок");
		UnitAssert.True(Has(s, "pure clause Inc 4 requires: (x >= 0)"), "requires из ведущего ASSERT");
		UnitAssert.True(Has(s, "  ensures: (x = (old(x) + 1))"), "снимок -> old")
	END TestPure;

	PROCEDURE TestPureRejectsAnnotations*;
		VAR s: ObvStr.Str; st: INTEGER;
	BEGIN
		s := Check("MODULE M; (*@ module invariant: TRUE *) END M.", TRUE, st);
		UnitAssert.EqualInt(1, st, "ошибка");
		UnitAssert.True(Has(s, "1:11: error: --pure"), "позиция (*@")
	END TestPureRejectsAnnotations;

END Obv_devSema.
