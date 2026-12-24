MODULE FrUse;
(* Рамка из заглушки (modifies): вызов импортной процедуры хавочит только заявленное; без modifies — как раньше
   (импорт без контракта может звать обратно модуль: свои глобалы и куча забываются). *)
IMPORT FrLib;
VAR g: INTEGER;

PROCEDURE KeepsOwn*;
BEGIN g := 1; FrLib.Bump; ASSERT(g = 1) END KeepsOwn;

PROCEDURE KeepsOther*;
	VAR t: INTEGER;
BEGIN t := FrLib.total; FrLib.Bump; ASSERT(FrLib.total = t) END KeepsOther;

PROCEDURE CountChanges*;
	VAR c: INTEGER;
BEGIN c := FrLib.count; FrLib.Bump; ASSERT(FrLib.count = c) END CountChanges;

PROCEDURE PureCall*;
	VAR r: INTEGER;
BEGIN g := 1; r := FrLib.Pure(3); ASSERT(g = 1) END PureCall;

PROCEDURE NoFrame*;
BEGIN g := 1; FrLib.Opaque; ASSERT(g = 1) END NoFrame;

END FrUse.
