MODULE DynClass;
(* Варианты динамического типа (ObvVc.Variants, DynTests; sweep_2026-12-26.md, исправления): если параметр-запись виден
	телу только через x(T), x IS T, WITH x: T и поля, проверяется один вариант на класс типов с одинаковыми ответами
	«расширяет T». Nested: проверка D внутри WITH x: B (x(B) IS D) — свой класс, ASSERT в варианте D не доказан
	(NestedBad). Method: x.Show — вызов метода (привязка по типу), перебор всех расширений. Plain: без проверок —
	один вариант *)

	TYPE
		A* = EXTENSIBLE RECORD n: INTEGER END;
		B* = EXTENSIBLE RECORD (A) END;
		C* = RECORD (A) END;
		D* = RECORD (B) END;
		E* = RECORD (B) END;

	PROCEDURE (VAR a: A) Show* (): INTEGER, NEW, EXTENSIBLE; BEGIN RETURN 0 END Show;

	PROCEDURE (VAR d: D) Show* (): INTEGER; BEGIN RETURN 1 END Show;

	PROCEDURE NestedBad* (VAR x: A);
	BEGIN
		WITH x: B DO
			IF x IS D THEN ASSERT(x.n = 1) END
		ELSE
		END
	END NestedBad;

	PROCEDURE MethodBad* (VAR x: A);
	BEGIN
		ASSERT(x.Show() = 0)
	END MethodBad;

	PROCEDURE PlainBad* (VAR x: A);
	BEGIN
		ASSERT(x.n = 0)
	END PlainBad;

END DynClass.
