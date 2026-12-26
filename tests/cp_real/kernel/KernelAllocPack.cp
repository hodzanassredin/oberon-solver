MODULE KernelAllocPack;
(** Срез распределителя кучи BlackBox (amd64) для пилота ADR 0012 / docs/findings/kernel_allocator_pilot.md.

	ИСПРАВЛЕННАЯ версия: active_bb System/Mod64/Kernel.cp на коммите 2c49a208 (исправление «sliver» в NewBlock:
	IF a = 16 THEN INC(tsize, 16); a := 0 END); в остальном совпадает с KernelAlloc.cp (до исправления, 2c49a208^)
	и Lin/Mod64/Kernel.cp (LinKernel.AllocateClusterMem); лицензия — tests/cp_real/LICENSE.txt (BSD-2, BlackBox).
	Процедуры ниже скопированы без изменений, кроме перечисленного:
	- строки только для отладки (IF debug ... FinChainHit / watcher) убраны: debug = FALSE;
	- monoClusterMem — константа FALSE (конфигурация Linux: многокластерная куча), поэтому ветка
	  MakeFreeMonocluster в NewBlock мертва и тело MakeFreeMonocluster заменено заглушкой;
	- AllocateCluster: platform.AllocateClusterMem — вызов локальной копии LinKernel.AllocateClusterMem
	  (метод платформы -> процедура), ASSERT(platform.initialized, 99) и диагностика цепочки кластеров
	  (циклы с HALT(77), логгер) убраны;
	- FastCollect/Collect (сборщик мусора) — пустые заглушки: контракт GetOldFreeBlock не зависит от
	  состояния кучи, поэтому сборка на выводы о NewBlock не влияет;
	- TypeDesc сокращён до одного поля (нужен только как тип tag); Reducer — без метода Reduce (здесь не зовётся).
	Требования распределителя записаны в слое tests/cp_real/kernel/KernelAlloc.ann (код не тронут).

	KernelAllocPack (TASK.md 16, docs/findings/kernel_allocator_pilot.md): KernelAllocFix плюс только призрачные операторы
	Formal (окна Formal.Unpack(p^) .. Formal.Pack(p^) в MakeFreeMulticluster) и слой KernelAllocPack.ann с инвариантом
	объекта кластера «выровнен на 4096, следующий кластер упакован» (packed object invariant). Код (без IF Formal.check)
	совпадает с KernelAllocFix. *)

	IMPORT S := SYSTEM, Libc := LinLibc, Formal;

	CONST
		N = 512 DIV 16;	(* free lists: свой список на каждый размер до 512 байт,
			больше — последний, общий. При одном списке на всё больше 128 байт
			цена выделения зависела от длины этого списка. *)
		NW = (N + 15) DIV 16;	(* 16-битных слов битовой карты непустых списков *)
		debug = FALSE;
		monoClusterMem = FALSE;	(* срез: Linux, многокластерная куча *)
		clusterSize = 65536 * 4;	(* LinKernel: heap cluster size *)
		monoClusterSize = 1536 * 100000H;	(* LinKernel *)

	TYPE
		Type = POINTER TO TypeDesc;
		TypeDesc = RECORD [untagged] size: INTEGER END;	(* срез: в Kernel — описатель типа *)
		Reducer = POINTER TO ABSTRACT RECORD next: Reducer END;	(* срез: в Kernel экспортирован, с методом Reduce *)

		Block = POINTER TO RECORD [untagged]
			tag: Type;
			last: S.ADDRESS;		(* arrays: last element *)
			actual: S.ADDRESS;	(* arrays: used during mark phase *)
			first: S.ADDRESS		(* arrays: first element *)
		END;

		FreeBlock = POINTER TO FreeDesc;

		FreeDesc = RECORD [untagged]
			tag: Type;		(* f.tag = ADR(f.size) *)
			size: INTEGER;
			next: FreeBlock
		END;

		Cluster = POINTER TO RECORD [untagged]
			size: INTEGER;	(* total size *)
			next: Cluster;
			max: S.ADDRESS	(* exe: reserved size, dll: original address *)
			(* start of first block *)
		END;

	VAR
		root: Cluster;	(* cluster list *)
		free: ARRAY N OF FreeBlock;	(* free list *)
		nonEmpty: ARRAY NW OF SET;	(* бит i — free[i] не пуст: поиск бакета не идёт по пустым *)
		sentinel: FreeBlock;
		allocated: LONGINT;	(* bytes allocated on BlackBox heap *)
		allocCount: LONGINT;	(* монотонный счётчик успешных NewBlock (для Loop) *)
		gcGoal: LONGINT;	(* Инвариант: после Sweep = выжившее + MAX(выжившее * gcPercent DIV 100, gcMinGrowth) *)
		used: LONGINT;	(* bytes allocated on system heap *)
		dontCollect: BOOLEAN;

	PROCEDURE Erase (adr: S.ADDRESS; words: INTEGER);
		TYPE IntArr = POINTER TO ARRAY [untagged] OF INTEGER;
		VAR p: IntArr; i: INTEGER;
	BEGIN
		p := S.VAL(IntArr, adr);
		FOR i := 0 TO words - 1 DO p[i] := 0 END
	END Erase;

	(* LinKernel (Lin/Mod64/Kernel.cp): метод платформы — здесь процедура *)
	PROCEDURE AllocateClusterMem (VAR size: S.ADDRESS; OUT base, capacity: S.ADDRESS);
	(** Allocate at least size bytes of memory for a heap cluster; return base, actually allocated capacity and committed size
	Post: base MOD 16 = 0, 60 *)
		CONST protection = Libc.PROT_READ + Libc.PROT_WRITE; 
			flags = Libc.MAP_PRIVATE + Libc.MAP_ANON;	(* 64-бит: куча может быть выше 4 ГБ — GC ходит полными LONGINT-адресами *)
		VAR s: S.ADDRESS;
	BEGIN
		(* IF platform.p.Debug() THEN log.String("LinKernel.AllocateClusterMem "); log.Int(size) END; *)
		IF monoClusterMem THEN s := MAX(size, monoClusterSize) ELSE s := MAX(size, clusterSize) END;
		base := Libc.mmap(0, s, protection, flags, -1, 0);
		IF (base = Libc.MAP_FAILED) & (s # size) THEN
			s := size;
			base := Libc.mmap(0, s, protection, flags, -1, 0) 
		END;
		IF base = Libc.MAP_FAILED THEN base := 0
		ELSE size := s; capacity := s
		END;
		(* IF platform.p.Debug() THEN log.String(' '); log.Int(size); log.Ln END *)
	END AllocateClusterMem;

	PROCEDURE AllocateCluster (size: INTEGER; VAR c: Cluster);
	(** Allocate cluster c of at least size bytes in either mono- or multi-cluster heap layout *)
		VAR a, base, capacity, sz: S.ADDRESS;
	BEGIN
		sz := size; AllocateClusterMem(sz, base, capacity);
		ASSERT((sz >= 0) & (sz < 80000000L), 61);	(* Cluster.size: INTEGER — кластер < 2 ГБ *)
		IF base = 0 THEN c := NIL
		ELSE
			IF monoClusterMem THEN 
				ASSERT(base MOD 16 = 0, 60);
				c := S.VAL(Cluster, base); c.size := SHORT(sz); c.max := capacity
				(*INC(total, size)*)
				(* ;IF debug THEN BString("monoClusterMem: c.max = "); BHex(c.max); BLn END; *)
			ELSE 
				a := (base + 15) DIV 16 * 16; c := S.VAL(Cluster, a); 
				c.max := base; 
				c.size := SHORT(capacity - (a - base));
				(*INC(total, size)*) 
				(* ;IF debug THEN BString("~monoClusterMem: c.max = "); BHex(c.max); BLn END; *)
			END;
			INC(used, sz);
		END
		(* post: (c = NIL) OR (c MOD 16 = 0) & (c.size >= size) *)
	END AllocateCluster;

	PROCEDURE FastCollect;	(* срез: сборщик вне среза *)
	END FastCollect;

	PROCEDURE Collect;	(* срез: сборщик вне среза *)
	END Collect;

	PROCEDURE IndexInsert (c: Cluster);	(* срез: индекс кластеров для InHeap вне среза *)
	END IndexInsert;

	PROCEDURE MarkBucket (i: INTEGER);
	(* Пост: бакет i отмечен непустым. *)
	BEGIN
		INCL(nonEmpty[i DIV 16], i MOD 16)
	END MarkBucket;

	PROCEDURE UnmarkBucket (i: INTEGER);
	(* Пост: free[i] пуст — бакет не отмечен. *)
	BEGIN
		ASSERT(free[i] = sentinel, 33);
		EXCL(nonEmpty[i DIV 16], i MOD 16)
	END UnmarkBucket;

	PROCEDURE FirstBucket (from: INTEGER): INTEGER;
	(* Пост: наименьший i >= from, у которого free[i] не пуст; N — нет такого.
	   Номер бита в 16-битном слове — делением пополам, без обхода битов. *)
		VAR w, k, x, n: INTEGER; m: SET;
	BEGIN
		w := from DIV 16; k := from MOD 16;
		WHILE w < NW DO
			m := nonEmpty[w];
			IF m # {} THEN
				m := m * {k..15};
				IF m # {} THEN
					x := ORD(m); n := 0;
					IF x MOD 256 = 0 THEN INC(n, 8); x := x DIV 256 END;
					IF x MOD 16 = 0 THEN INC(n, 4); x := x DIV 16 END;
					IF x MOD 4 = 0 THEN INC(n, 2); x := x DIV 4 END;
					IF x MOD 2 = 0 THEN INC(n) END;
					RETURN w * 16 + n
				END
			END;
			INC(w); k := 0
		END;
		RETURN N
	END FirstBucket;

	PROCEDURE Insert (blk: FreeBlock; size: INTEGER);	(* insert block in free list *)
		VAR i: INTEGER;
	BEGIN
		ASSERT(size > 0, 30);
		blk.size := size - 8; blk.tag := S.VAL(Type, S.ADR(blk.size));	(* 64-бит: stored = total - 8 (было -4) *)
		i := MIN(N - 1, (blk.size DIV 16));
		blk.next := free[i]; free[i] := blk;
		MarkBucket(i)
	END Insert;

	PROCEDURE GetOldFreeBlock (size: INTEGER; OUT fb: FreeBlock);	(* size MOD 16 = 0 *)
		VAR b, l: FreeBlock; s, i, i0: INTEGER;
	BEGIN
		s := size - 8;	(* free size field = total - 8 *)
		i0 := MIN(N - 1, s DIV 16);
		(* 64-бит: остаток a = b.size - s: a = 16 нельзя ни Insert (минимум 32), ни absorb
		   (Next его не видит — sweep проваливается в sliver и падает). До 512 байт
		   у каждого размера свой бакет, поэтому бакет i0+1 — это ровно блоки с
		   остатком 16: весь бакет не годится и пропускается. Битовая карта
		   nonEmpty ведёт сразу к следующему непустому бакету, а не по пустым:
		   цена выдачи не зависит от того, сколько списков пусто. *)
		b := NIL;
		IF i0 < N - 1 THEN	(* точный класс: любой блок списка годится *)
			i := i0;
			IF (i MOD 16) IN nonEmpty[i DIV 16] THEN
				b := free[i]; ASSERT(b # sentinel, 34);
				free[i] := b.next; IF free[i] = sentinel THEN UnmarkBucket(i) END
			END
		END;
		IF b = NIL THEN
			IF i0 < N - 1 THEN
				i := FirstBucket(i0 + 1);
				IF (i = i0 + 1) & (i0 + 1 < N - 1) THEN i := FirstBucket(i0 + 2) END	(* остаток 16 *)
			ELSE i := i0	(* общий бакет больше 512: перебрать список *)
			END;
			WHILE (b = NIL) & (i < N) DO
				l := NIL; b := free[i];
				WHILE (b # sentinel) & ((b.size < s) OR (b.size - s = 16)) DO l := b; b := b.next END;
				IF b # sentinel THEN
					IF l = NIL THEN free[i] := b.next ELSE l.next := b.next END;
					IF free[i] = sentinel THEN UnmarkBucket(i) END
				ELSE
					b := NIL; i := FirstBucket(i + 1)
				END
			END
		END;
		fb := b
	END GetOldFreeBlock;

	PROCEDURE MakeFreeMonocluster (tsize: INTEGER; OUT fb: FreeBlock);	(* срез: monoClusterMem = FALSE, вызов мёртв *)
	BEGIN
		fb := NIL
	END MakeFreeMonocluster;

	PROCEDURE MakeFreeMulticluster (tsize: INTEGER; OUT fb: FreeBlock);
	(** Assuming there's no free block of at least tsize, make a new free block of at least tsize bytes in multicluster heap mode *)
		VAR a, s: INTEGER; b: FreeBlock; new, c: Cluster; r: Reducer;
	BEGIN
		AllocateCluster(tsize + 24, new);	(* 3) allocate a new cluster *)
		IF new # NIL THEN
			IF (root = NIL) OR (S.VAL(LONGINT, new) < S.VAL(LONGINT, root)) THEN
				IF Formal.check THEN Formal.Unpack(new^) END;
				new.next := root;
				IF Formal.check THEN Formal.Pack(new^) END;
				root := new
			ELSE
				c := root;
				WHILE (c.next # NIL) & (S.VAL(LONGINT, new) > S.VAL(LONGINT, c.next)) DO c := c.next END;
				IF Formal.check THEN Formal.Unpack(new^) END;
				new.next := c.next;
				IF Formal.check THEN Formal.Pack(new^); Formal.Unpack(c^) END;
				c.next := new;
				IF Formal.check THEN Formal.Pack(c^) END
			END;
			IndexInsert(new);
			b := S.VAL(FreeBlock, S.VAL(LONGINT, new) + 24);
			b.size := (new.size - 24) DIV 16 * 16 - 8
		ELSE
			b := NIL	(* 4) give up *)
		END;
		fb := b
	END MakeFreeMulticluster;

	PROCEDURE NewBlock (size: INTEGER): Block;
		VAR tsize, a, s: INTEGER; b: FreeBlock; new, c: Cluster; r: Reducer; collected: BOOLEAN;
	BEGIN
		ASSERT(size >= 0, 20);
		IF size > MAX(INTEGER) - 55 THEN RETURN NIL END; (* rounded block plus cluster header must fit INTEGER *)
		tsize := (size + 23) DIV 16 * 16;	(* 64-бит: тег 8 байт + запас; минимум для Erase от b+8 *)
		IF tsize < 32 THEN tsize := 32 END;	(* FreeDesc = 24 байта, но шаг обязан быть кратен 16 *)
		GetOldFreeBlock(tsize, b);	(* 1) search for free block *)
		(* 2) Сборка — только когда с прошлой сборки выделено достаточно (gcGoal);
		   иначе куча растёт без сборки. Не удалось вырастить — собираем. *)
		collected := FALSE;
		IF (b = NIL) & ~dontCollect & (allocated >= gcGoal) THEN
			FastCollect; GetOldFreeBlock(tsize, b);	(* 2) collect *)
			IF b = NIL THEN
				Collect; GetOldFreeBlock(tsize, b);	(* 2a) fully collect *)
			END;
			collected := TRUE
		END;
		IF b = NIL THEN 
			IF monoClusterMem THEN
				MakeFreeMonocluster(tsize, b)
			ELSE
				MakeFreeMulticluster(tsize, b)
			END
		END;
		IF (b = NIL) & ~dontCollect & ~collected THEN
			FastCollect; GetOldFreeBlock(tsize, b);
			IF b = NIL THEN Collect; GetOldFreeBlock(tsize, b) END
		END;
		IF b # NIL THEN (* b # NIL *)
			a := b.size + 8 - tsize;	(* free size field = total - 8 *)
			IF a = 16 THEN INC(tsize, 16); a := 0 END;	(* свежий блок MakeFree* не проверен на осколок: отдаём его целиком *)
			ASSERT((a = 0) OR (a >= 32), 22);	(* a = 16: sliver, Next его не увидит (см. GetOldFreeBlock) *)
			IF a >= 32 THEN Insert(S.VAL(FreeBlock, S.VAL(LONGINT, b) + tsize), a) END;
			IF size > 0 THEN Erase(S.ADR(b.size), (size + 3) DIV 4) END;
			INC(allocated, tsize); INC(allocCount)
		END;
		RETURN S.VAL(Block, b)
	END NewBlock;

END KernelAllocPack.
