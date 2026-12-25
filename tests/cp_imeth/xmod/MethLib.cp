MODULE MethLib;
(* Библиотека с методами импортных типов для клиентов (TASK.md 13.10): NEW-метод Inc, EXTENSIBLE Get со своим
	контрактом, ABSTRACT Area со спецификацией Shape_Area_Contract, наследуемый Counter.Reset из Base. *)

	IMPORT F := Formal;

	TYPE
		Base* = POINTER TO EXTENSIBLE RECORD END;
		Counter* = POINTER TO EXTENSIBLE RECORD (Base) n-: INTEGER END;
		Shape* = POINTER TO ABSTRACT RECORD w-: INTEGER END;

	PROCEDURE (b: Base) Reset* (v: INTEGER), NEW, EXTENSIBLE;
	BEGIN
		IF F.check THEN F.Requires(v >= 0) END
	END Reset;

	PROCEDURE (c: Counter) Inc* (d: INTEGER), NEW;
	BEGIN
		IF F.check THEN F.Requires((d > 0) & (c.n < 1000) & (d < 1000)); F.Ensures(c.n = F.OldInt(c.n) + d) END;
		c.n := c.n + d
	END Inc;

	PROCEDURE (c: Counter) Get* (): INTEGER, NEW, EXTENSIBLE;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() = c.n) END;
		RETURN c.n
	END Get;

	PROCEDURE (s: Shape) Area* (): INTEGER, NEW, ABSTRACT;

	PROCEDURE Shape_Area_Contract (s: Shape): INTEGER;
	BEGIN
		IF F.check THEN F.Contract; F.Requires(s.w > 0); F.Ensures(F.ResultInt() >= 0) END;
		RETURN 0
	END Shape_Area_Contract;

END MethLib.
