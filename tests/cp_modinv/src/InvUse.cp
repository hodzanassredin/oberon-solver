MODULE InvUse;
(* Клиент InvLib: clock # NIL и 0 <= level <= 2 из заглушки — доказаны (Ticks, Pick), log — нет (LogTicks: FAIL) *)

	IMPORT InvLib;

	VAR tab: ARRAY 3 OF INTEGER;

	PROCEDURE Ticks* (): INTEGER; BEGIN RETURN InvLib.clock.ticks END Ticks;
	PROCEDURE Pick* (): INTEGER; BEGIN RETURN tab[InvLib.level] END Pick;
	PROCEDURE LogTicks* (): INTEGER; BEGIN RETURN InvLib.log.ticks END LogTicks;

END InvUse.
