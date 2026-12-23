MODULE ConfSliver;
(** Воспроизведение трапа Kernel.NewBlock ASSERT 22 («a = 16: sliver») мира BB64LIN (docs/findings/bb_kernel_sliver.md).
	Новый кластер кучи BB64LIN (LinKernel.AllocateClusterMem) — не меньше clusterSize = 262144 байт; его единственный
	свободный блок (MakeFreeMulticluster) — (262144 - 24) DIV 16 * 16 = 262112 байт с заголовком. Запрос с
	tsize = 262096 (на 16 меньше) берёт этот блок, и остаток 16 байт — «осколок», который NewBlock запрещает
	ASSERT 22. GetOldFreeBlock такие блоки обходит, а свежий блок MakeFreeMulticluster/MakeFreeMonocluster — нет.
	NEW(p, n) массива BYTE: size = 28 + n, tsize = (size + 23) DIV 16 * 16 = 262096 при n = 262045 .. 262060. *)

	IMPORT Console, Strings;

	PROCEDURE Int (IN label: ARRAY OF CHAR; x: INTEGER);
		VAR s: ARRAY 32 OF CHAR;
	BEGIN
		Strings.IntToString(x, s); Console.WriteStr(label); Console.WriteStr(s); Console.WriteLn
	END Int;

	(** n = 262050: трап ASSERT 22 в Kernel.NewBlock *)
	PROCEDURE Sliver*;
		VAR p: POINTER TO ARRAY OF BYTE;
	BEGIN
		NEW(p, 262050); Int("allocated, LEN = ", LEN(p^))
	END Sliver;

	(** контроль: на 32 байта меньше (остаток 48 — обычный свободный блок) *)
	PROCEDURE Ok*;
		VAR p: POINTER TO ARRAY OF BYTE;
	BEGIN
		NEW(p, 262018); Int("allocated, LEN = ", LEN(p^))
	END Ok;

END ConfSliver.
