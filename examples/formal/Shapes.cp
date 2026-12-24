MODULE FormalShapes;
(* Контракты абстрактных и расширяемых методов (docs/discussion/formal-module.md, раздел 11).
	Спецификация метода T.M — процедура-контракт T_M_Contract с Formal.Contract. Вызов x.M() по открытой
	привязке проверяется по спецификации; каждое переопределение доказывает поведенческую подтипизацию:
	предусловие спецификации влечёт предусловие переопределения, постусловие переопределения — постусловие
	спецификации. Rect.Area нарушает спецификацию (площадь может быть отрицательной) — FAIL. *)

	IMPORT F := Formal;

	TYPE
		Shape* = POINTER TO ABSTRACT RECORD END;
		Square* = POINTER TO RECORD (Shape) side*: INTEGER END;
		Rect* = POINTER TO RECORD (Shape) w*, h*: INTEGER END;

	PROCEDURE (s: Shape) Area* (): INTEGER, NEW, ABSTRACT;

	PROCEDURE Shape_Area_Contract (s: Shape): INTEGER;
	(* спецификация Shape.Area: площадь неотрицательна *)
	BEGIN
		IF F.check THEN F.Contract; F.Ensures(F.ResultInt() >= 0) END;
		RETURN 0
	END Shape_Area_Contract;

	PROCEDURE (s: Shape) Sides* (): INTEGER, NEW, EXTENSIBLE;
	(* расширяемый метод: его собственный контракт — спецификация для переопределений *)
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() >= 0) END;
		RETURN 0
	END Sides;

	PROCEDURE (s: Square) Area* (): INTEGER;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() = s.side * s.side) END;
		RETURN s.side * s.side
	END Area;

	PROCEDURE (s: Square) Sides* (): INTEGER;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() = 4) END;
		RETURN 4
	END Sides;

	PROCEDURE (r: Rect) Area* (): INTEGER;
	(* нарушает спецификацию: w * h может быть < 0 *)
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() = r.w * r.h) END;
		RETURN r.w * r.h
	END Area;

	PROCEDURE Total* (a, b: Shape): INTEGER;
		VAR x, y: INTEGER;
	BEGIN
		ASSERT((a # NIL) & (b # NIL), 20);
		x := a.Area(); y := b.Area();
		IF F.check THEN F.Ensures(F.ResultInt() >= 0) END;
		IF x > MAX(INTEGER) - y THEN RETURN MAX(INTEGER) END;
		RETURN x + y
	END Total;

	PROCEDURE Corners* (s: Shape): INTEGER;
		VAR k: INTEGER;
	BEGIN
		ASSERT(s # NIL, 20);
		k := s.Sides();
		IF F.check THEN F.Ensures(F.ResultInt() >= 0) END;
		RETURN k
	END Corners;

END FormalShapes.
