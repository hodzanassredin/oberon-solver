MODULE InitOnce;
(* Выводимый инвариант «x # NIL» (docs/findings/sweep_2026-12-26.md, исправления; ObvVc.InitOnce): a — NEW в теле модуля
	до любого вызова и больше нигде не пишется — на входе процедур a # NIL (UseA доказана); b — NEW после вызова (обратный
	вызов мог застать b = NIL), c — пишется процедурой (c := NIL), d — экспорт * (пишут другие модули): без допущения
	(UseB, UseC, UseD не доказаны); e — NEW дважды: каждая запись — NEW, с ObvModInv доказана (UseE); после хавока цикла допущение повторяется (Pump: buf # NIL; buf^ на месте VAR-параметра — длина не хавочится, VarDeref.cp) *)

	TYPE R = POINTER TO RECORD n: INTEGER END; S = POINTER TO ABSTRACT RECORD END;

	VAR a, b, c, e: R; d*: R; buf: POINTER TO ARRAY OF BYTE;

	PROCEDURE Init; BEGIN END Init;

	PROCEDURE SetC*; BEGIN c := NIL END SetC;

	PROCEDURE UseA* (): INTEGER; BEGIN RETURN a.n END UseA;

	PROCEDURE UseAInner (): INTEGER; BEGIN RETURN a.n END UseAInner;

	PROCEDURE UseB* (): INTEGER; BEGIN RETURN b.n END UseB;

	PROCEDURE UseC* (): INTEGER; BEGIN RETURN c.n END UseC;

	PROCEDURE UseD* (): INTEGER; BEGIN RETURN d.n END UseD;

	PROCEDURE UseE* (): INTEGER; BEGIN RETURN e.n END UseE;

	PROCEDURE (s: S) Out (VAR x: ARRAY OF BYTE; OUT n: INTEGER), NEW, ABSTRACT;

	PROCEDURE Pump* (s: S);	(* buf^ на месте VAR-параметра метода: buf в хавоке цикла, допущение buf # NIL повторяется *)
		VAR n: INTEGER;
	BEGIN
		IF s # NIL THEN REPEAT s.Out(buf^, n); buf[0] := 1 UNTIL n <= 0 END
	END Pump;

BEGIN
	NEW(a); NEW(buf, 64); NEW(c); NEW(d); NEW(e); a.n := UseAInner(); Init; NEW(b); NEW(e)
END InitOnce.
