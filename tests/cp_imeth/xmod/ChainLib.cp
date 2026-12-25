MODULE ChainLib;
(* Методы-функции импортного типа для цепочек вызовов f().M (TASK.md 13.10) *)

	IMPORT F := Formal;

	TYPE
		Node* = POINTER TO RECORD v-: INTEGER; nx: Node END;

	PROCEDURE (n: Node) Next* (): Node, NEW;
	BEGIN
		RETURN n.nx
	END Next;

	PROCEDURE (n: Node) Val* (): INTEGER, NEW;
	BEGIN
		IF F.check THEN F.Ensures(F.ResultInt() = n.v) END;
		RETURN n.v
	END Val;

END ChainLib.
