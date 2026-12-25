MODULE MethClientBad;
(* Нарушения контрактов методов импортных типов: каждая процедура — FAIL на предусловии метода (или на
	утверждении, которое следовало бы только из неверной привязки). *)

	IMPORT F := Formal, L := MethLib;

	PROCEDURE BadInc* (c: L.Counter);
	BEGIN
		IF F.check THEN F.Requires(c # NIL) END;
		c.Inc(0)
	END BadInc;

	PROCEDURE BadArea* (s: L.Shape): INTEGER;
	BEGIN
		IF F.check THEN F.Requires(s # NIL) END;
		RETURN s.Area()
	END BadArea;

	PROCEDURE BadReset* (c: L.Counter);
	BEGIN
		IF F.check THEN F.Requires(c # NIL) END;
		c.Reset(-1)
	END BadReset;

	(* открытый Get: переопределение может менять кучу — c.n после вызова неизвестно *)
	PROCEDURE OpenFrame* (c: L.Counter);
		VAR k: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((c # NIL) & (c.n = 1)) END;
		k := c.Get(); ASSERT(c.n = 1)
	END OpenFrame;

	PROCEDURE NilRecv* (c: L.Counter);
	BEGIN
		c.Inc(1)
	END NilRecv;

END MethClientBad.
