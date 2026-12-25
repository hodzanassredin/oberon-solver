MODULE MethClient;
(* Вызовы методов импортных типов (MethLib.def): NEW-метод — по своему контракту, открытый — по спецификации
	(Shape_Area_Contract или собственный контракт EXTENSIBLE Get) с полной рамкой, унаследованный Reset — от базы; вызов базового метода m.Get^ из переопределения (импортного и своего). PROVED. *)

	IMPORT F := Formal, L := MethLib;

	TYPE
		My* = POINTER TO EXTENSIBLE RECORD (L.Counter) END;
		My2* = POINTER TO RECORD (My) END;

	(* переопределение импортного метода: вызов базового m.Get^ — по контракту L.Counter_Get *)
	PROCEDURE (m: My) Get* (): INTEGER, EXTENSIBLE;
		VAR k: INTEGER;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() = m.n) END;
		k := m.Get^(); ASSERT(k = m.n);
		RETURN k
	END Get;

	(* вызов базового метода этого модуля: тело My_Get (ObvCpLower) *)
	PROCEDURE (m: My2) Get* (): INTEGER;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() = m.n) END;
		RETURN m.Get^()
	END Get;

	(* метод базы через расширение этого модуля без своего Inc *)
	PROCEDURE BumpMy* (m: My);
	BEGIN
		IF F.check THEN F.Requires((m # NIL) & (m.n >= 0) & (m.n < 10)) END;
		m.Inc(1); ASSERT(m.n >= 1)
	END BumpMy;

	PROCEDURE Bump* (c: L.Counter);
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (c.n >= 0) & (c.n < 10)) END;
		c.Inc(2); ASSERT(c.n >= 2); c.Inc(3)
	END Bump;

	PROCEDURE Read* (c: L.Counter): INTEGER;
		VAR k: INTEGER;
	BEGIN
		IF F.check THEN F.Requires(c # NIL) END;
		k := c.Get(); ASSERT(k = c.n);
		c.Reset(0);
		RETURN k
	END Read;

	PROCEDURE Area* (s: L.Shape): INTEGER;
		VAR a: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((s # NIL) & (s.w > 0)); F.Ensures(F.ResultInt() >= 0) END;
		a := s.Area();
		RETURN a
	END Area;

END MethClient.
