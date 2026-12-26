MODULE ObvStubs;
(** Интерфейсы импортируемых модулей из файлов-заглушек (stubs.py):
	M.def, M.obn, M.Mod, M.mod в каталогах --stubs. Объявления, которые
	не разрешаются, отбрасываются (dropped); поля неподдержанных типов —
	заглушки Unsupported (lenient fields). *)

	IMPORT ObvStr, ObvBuf, ObvMap, ObvErrors, ObvJsonIo, A := ObvAst, T := ObvTypes, C := ObvSemCore, ObvO7Parse;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;

		StubModule* = POINTER TO RECORD
			name*, path*: Str;
			constants*, types*, vars*, procs*: Map;	(** ConstValue, T.Type, VarInfo, ProcInfo *)
			records*: A.List;	(** T.Record, объявленные здесь *)
			dropped*: Map;	(** имя -> T.Name (сообщение) *)
			notes*: A.List;	(** T.Name *)
			specs*: Map;	(** C.SpecFunction: функции спецификаций заглушки (function:/definition:/measure:), imported *)
			lemmas*: A.List;	(** ObvSema.Lemma: леммы заглушки (lemma:, ObvStubGen; открытая задача 6) — доказаны модулем-источником *)
			methods*: Map	(** псевдопроцедура метода T_M -> T.Name "open"/"closed": (*@ method: open|closed T_M *) модульного уровня
				(ObvStubGen); заглушка без них — методы не помечены (клиент считает их открытыми) *);
			ghosts*: A.Names;	(** (*@ ghost field T.f *) модульного уровня: поле f типа T только в спецификации (TASK.md 16.6) —
				его меняют лишь процедуры заглушки, чей контракт его называет; вызов чужого кода его не трогает *)
			initFields*, initWriters*: A.Names;	(** (*@ init field T.f: W1, W2 *) модульного уровня (TASK.md 16.6, доверие):
				поле f экспортировано только для чтения (f-), его пишет лишь код модуля и только при инициализации объекта
				процедурами Wi (имена процедур или методов заглушки, T_M или M); initWriters — "W1,W2" (пусто — нет) *)
			invariants*: A.Names;	(** (*@ exported invariant: P *) — текст P над именами модуля (formal-module.md, раздел 18) *)
			invReasons*: A.Names;	(** по invariants: "" — доказан модулем; иначе причина доверия ((*@ exported trusted: R *) следом) *)
			generated*: BOOLEAN	(** написана ObvStubGen (строка «сгенерировано scripts/cp_stubgen.py»): её nocallback проверен
				модулем-источником; у рукописной — доверие (ObvSema: список trusted) *)
		END;

		Loader* = POINTER TO RECORD
			dirs*: A.Names;
			cache*: Map;	(** имя -> StubModule или NIL (нет заглушки) *)
			loading: Map
		END;

		Drop = POINTER TO RECORD (C.ErrHandler) stub: StubModule END;

	VAR
		specHook*: PROCEDURE (m: A.Module; types, constants: Map): Map;	(** ObvSema: функции спецификаций заглушки *)
		lemmaHook*: PROCEDURE (m: A.Module; types, constants, specs: Map): A.List;	(** ObvSema: леммы заглушки (их формулы — и функции specs) *)

	PROCEDURE NewLoader* (dirs: A.Names): Loader;
		VAR l: Loader;
	BEGIN
		NEW(l); l.dirs := dirs; IF l.dirs = NIL THEN l.dirs := A.NewNames() END;
		l.cache := ObvMap.New(); l.loading := ObvMap.New();
		RETURN l
	END NewLoader;

	PROCEDURE (d: Drop) Handle- (name: Str; e: ObvErrors.Error);
	BEGIN
		d.stub.dropped.Put(name^, T.Box(e.msg))
	END Handle;

	PROCEDURE DropErr (stub: StubModule; name: Str);
	(* drop(decl, exc) по текущей ошибке; ошибка снимается *)
		VAR e: ObvErrors.Error;
	BEGIN
		e := T.err; T.Reset(); stub.dropped.Put(name^, T.Box(e.msg))
	END DropErr;

	PROCEDURE Latin1 (raw: ObvBuf.Buffer): Str;
	(* read_text(encoding="latin-1"): байт -> CHAR, переводы строк универсальные *)
		VAR b: ObvStr.Builder; i: INTEGER; c: CHAR;
	BEGIN
		b := ObvStr.NewBuilder(); i := 0;
		WHILE i < raw.len DO
			c := CHR(ORD(raw.data[i]) MOD 256); INC(i);
			IF c = 0DX THEN
				IF (i < raw.len) & (raw.data[i] = 0AX) THEN INC(i) END;
				c := 0AX
			END;
			b.Char(c)
		END;
		RETURN b.Done()
	END Latin1;

	PROCEDURE PathOf (IN dir, name, ext: ARRAY OF CHAR): Str;
	(* str(Path(dir) / f"{name}{ext}") *)
		VAR b: ObvStr.Builder; n: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder(); n := ObvStr.Len(dir);
		WHILE (n > 1) & (dir[n - 1] = "/") DO DEC(n) END;
		b.AddStr(ObvStr.Sub(dir, 0, n));
		IF (n > 0) & (dir[n - 1] # "/") THEN b.Char("/") END;
		b.Add(name); b.Add(ext);
		RETURN b.Done()
	END PathOf;

	PROCEDURE (l: Loader) Find (IN name: ARRAY OF CHAR; from: INTEGER; OUT text: Str; OUT dir: INTEGER): Str, NEW;
	(* первый файл заглушки name в каталогах from.. (dir — номер каталога) *)
		VAR i, k: INTEGER; p: Str; raw: ObvBuf.Buffer; ext: ARRAY 8 OF CHAR;
	BEGIN
		text := NIL; dir := -1;
		FOR i := from TO l.dirs.len - 1 DO
			FOR k := 0 TO 3 DO
				CASE k OF 0: ext := ".def" | 1: ext := ".obn" | 2: ext := ".Mod" | 3: ext := ".mod" END;
				p := PathOf(l.dirs.Get(i)^, name, ext);
				raw := ObvBuf.New();
				IF ObvJsonIo.ReadFile(p^, raw) THEN text := Latin1(raw); dir := i; RETURN p END
			END
		END;
		RETURN NIL
	END Find;

	PROCEDURE DeclName (x: ANYPTR): Str;
	BEGIN
		WITH x: A.ConstDecl DO RETURN x.name
		| x: A.TypeDecl DO RETURN x.name
		| x: A.VarDecl DO RETURN x.name
		| x: A.ProcDecl DO RETURN x.name
		ELSE RETURN NIL
		END
	END DeclName;

	PROCEDURE Declared (m: A.Module; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		FOR i := 0 TO m.consts.len - 1 DO IF DeclName(m.consts.Get(i))^ = name THEN RETURN TRUE END END;
		FOR i := 0 TO m.types.len - 1 DO IF DeclName(m.types.Get(i))^ = name THEN RETURN TRUE END END;
		FOR i := 0 TO m.vars.len - 1 DO IF DeclName(m.vars.Get(i))^ = name THEN RETURN TRUE END END;
		FOR i := 0 TO m.procs.len - 1 DO IF DeclName(m.procs.Get(i))^ = name THEN RETURN TRUE END END;
		RETURN FALSE
	END Declared;

	PROCEDURE MergeList (m: A.Module; dst, src: A.List; public: BOOLEAN);
		VAR i: INTEGER; x: ANYPTR; n: Str; exp: BOOLEAN;
	BEGIN
		FOR i := 0 TO src.len - 1 DO
			x := src.Get(i); n := DeclName(x);
			IF (n # NIL) & ~Declared(m, n^) THEN
				IF ~public THEN	(* дополнение из DEFINITION: в заглушке-модуле объявление открыто *)
					WITH x: A.ConstDecl DO x.exported := TRUE | x: A.TypeDecl DO x.exported := TRUE
					| x: A.VarDecl DO x.exported := TRUE | x: A.ProcDecl DO x.exported := TRUE ELSE END
				END;
				dst.Add(x)
			END
		END
	END MergeList;

	PROCEDURE Merge (m, extra: A.Module);
	(** Дополнение заглушки m объявлениями extra (заглушка того же модуля из следующего каталога --stubs,
		обычно сгенерированная): объявления, которых в m нет по имени (ручная заглушка приоритетнее, ADR 0012 п. 40).
		Импорты extra с новым псевдонимом добавляются. Процедуры extra без контракта — хавок, как любой вызов без контракта. *)
		VAR i: INTEGER; alias: Str; cs, ts, vs, ps: A.List;
	BEGIN
		FOR i := 0 TO extra.importAliases.len - 1 DO
			alias := extra.importAliases.Get(i);
			IF m.importAliases.Index(alias^) < 0 THEN
				m.importAliases.Add(alias); m.importReals.Add(extra.importReals.Get(i))
			END
		END;
		(* имена проверяются по m до слияния: объявления extra друг другу не мешают *)
		cs := A.NewList(); ts := A.NewList(); vs := A.NewList(); ps := A.NewList();
		MergeList(m, cs, extra.consts, m.isDefinition OR ~extra.isDefinition);
		MergeList(m, ts, extra.types, m.isDefinition OR ~extra.isDefinition);
		MergeList(m, vs, extra.vars, m.isDefinition OR ~extra.isDefinition);
		MergeList(m, ps, extra.procs, m.isDefinition OR ~extra.isDefinition);
		m.consts.AddAll(cs); m.types.AddAll(ts); m.vars.AddAll(vs); m.procs.AddAll(ps)
	END Merge;

	PROCEDURE HidePrivate (t: A.TypeExpr);
		VAR keep: A.List; i: INTEGER; fd: A.FieldDecl;
	BEGIN
		IF t = NIL THEN RETURN END;
		WITH t: A.RecordType DO
			keep := A.NewList();
			FOR i := 0 TO t.fields.len - 1 DO
				fd := t.fields.Get(i)(A.FieldDecl); IF fd.exported THEN keep.Add(fd) END
			END;
			t.fields := keep;
			FOR i := 0 TO keep.len - 1 DO HidePrivate(keep.Get(i)(A.FieldDecl).type) END
		| t: A.PointerType DO HidePrivate(t.target)
		| t: A.ArrayType DO HidePrivate(t.elem)
		ELSE
		END
	END HidePrivate;

	PROCEDURE RecordsIn* (t: T.Type; out, seen: A.List);
	(** _records_in *)
		VAR i: INTEGER;
	BEGIN
		IF t = NIL THEN RETURN END;
		FOR i := 0 TO seen.len - 1 DO IF seen.Get(i) = t THEN RETURN END END;
		seen.Add(t);
		WITH t: T.Pointer DO RecordsIn(t.target, out, seen)
		| t: T.Array DO RecordsIn(t.elem, out, seen)
		| t: T.Record DO
			out.Add(t);
			FOR i := 0 TO t.fields.len - 1 DO RecordsIn(t.fields.Get(i)(T.Field).type, out, seen) END;
			RecordsIn(t.base, out, seen)
		ELSE
		END
	END RecordsIn;

	PROCEDURE AddRecords (stub: StubModule; t: T.Type);
		VAR out: A.List;
	BEGIN
		out := A.NewList(); RecordsIn(t, out, A.NewList()); stub.records.AddAll(out)
	END AddRecords;

	PROCEDURE^ (l: Loader) Load* (name: Str): StubModule, NEW;

	PROCEDURE ParseStub (name, path, text: Str; OUT m: A.Module): BOOLEAN;
		VAR err: ObvErrors.Error; b: ObvStr.Builder;
	BEGIN
		ObvO7Parse.ParseInterface(text, m, err);
		IF err # NIL THEN
			b := ObvStr.NewBuilder(); b.Add("cannot parse stub "); b.AddStr(path); b.Add(": "); b.AddStr(err.msg);
			b.Add(" (line "); b.Int(err.line); b.Add(")"); T.FailB(b, 0, 0); RETURN FALSE
		END;
		IF m.name^ # name^ THEN
			b := ObvStr.NewBuilder(); b.Add("stub "); b.AddStr(path); b.Add(" declares module "); b.Repr(m.name^);
			b.Add(", expected "); b.Repr(name^); T.FailB(b, 0, 0); RETURN FALSE
		END;
		RETURN TRUE
	END ParseStub;

	PROCEDURE IsRequires (IN s: ARRAY OF CHAR): BOOLEAN;
	(* блок аннотации содержит предложение requires *)
		VAR i, j: INTEGER; w: ARRAY 9 OF CHAR;
	BEGIN
		w := "requires"; i := 0;
		WHILE s[i] # 0X DO
			j := 0; WHILE (j < 8) & (s[i + j] = w[j]) DO INC(j) END;
			IF j = 8 THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END IsRequires;

	PROCEDURE FieldType (e: A.Expr; params: A.List; rt: T.Type; bound: A.Names): T.Type;
	(* тип обозначения контракта заглушки, если он выводится просто (параметр, result, поле, ^, индекс); NIL — неизвестно.
		Поле, которого нет в записи заглушки (закрытое поле исходника, перенесённое старым ObvStubGen), — ошибка T.Fail:
		предложение с ним опускается при загрузке, а не роняет процедуру клиента в ObvVc *)
		VAR i: INTEGER; t: T.Type; f: T.Field; b: ObvStr.Builder; nb: A.Names; se: A.SetElem;
	BEGIN
		IF (e = NIL) OR ~T.Ok() THEN RETURN NIL END;
		WITH e: A.Ident DO
			IF bound.Index(e.name^) >= 0 THEN RETURN NIL END;
			FOR i := 0 TO params.len - 1 DO
				IF params.Get(i)(T.Param).name^ = e.name^ THEN RETURN params.Get(i)(T.Param).type END
			END;
			RETURN NIL
		| e: A.ResultExpr DO RETURN rt
		| e: A.Field DO
			t := FieldType(e.base, params, rt, bound);
			IF (t # NIL) & (t IS T.Pointer) THEN t := t(T.Pointer).target END;
			IF (t # NIL) & (t IS T.Record) THEN
				f := t(T.Record).FieldOf(e.name^);
				IF ~T.Ok() THEN T.Reset(); RETURN NIL END;
				IF f = NIL THEN
					b := ObvStr.NewBuilder(); b.Add("record "); b.AddStr(t.name); b.Add(" has no field '"); b.AddStr(e.name); b.Char("'");
					T.FailB(b, e.line, e.col); RETURN NIL
				END;
				RETURN f.type
			END;
			RETURN NIL
		| e: A.Deref DO
			t := FieldType(e.base, params, rt, bound);
			IF (t # NIL) & (t IS T.Pointer) & (t(T.Pointer).arr = NIL) THEN RETURN t(T.Pointer).target END;
			RETURN NIL
		| e: A.Index DO
			t := FieldType(e.base, params, rt, bound); IF FieldType(e.index, params, rt, bound) = NIL THEN END;
			IF (t # NIL) & (t IS T.Pointer) & (t(T.Pointer).arr # NIL) THEN RETURN t(T.Pointer).arr.elem END;
			IF (t # NIL) & (t IS T.Array) THEN RETURN t(T.Array).elem END;
			RETURN NIL
		| e: A.TypeGuard DO t := FieldType(e.base, params, rt, bound); RETURN NIL
		| e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO t := FieldType(e.args.Get(i)(A.Expr), params, rt, bound) END; RETURN NIL
		| e: A.BinOp DO t := FieldType(e.left, params, rt, bound); t := FieldType(e.right, params, rt, bound); RETURN NIL
		| e: A.UnOp DO t := FieldType(e.operand, params, rt, bound); RETURN NIL
		| e: A.OldExpr DO RETURN FieldType(e.inner, params, rt, bound)
		| e: A.QuantExpr DO
			nb := A.NewNames(); FOR i := 0 TO bound.len - 1 DO nb.Add(bound.Get(i)) END;
			FOR i := 0 TO e.vars.len - 1 DO nb.Add(e.vars.Get(i)) END;
			t := FieldType(e.domain, params, rt, nb); t := FieldType(e.body, params, rt, nb); RETURN NIL
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); t := FieldType(se.first, params, rt, bound); t := FieldType(se.last, params, rt, bound)
			END;
			RETURN NIL
		ELSE RETURN NIL
		END
	END FieldType;

	PROCEDURE FieldsOk (c: A.Contract; params: A.List; rt: T.Type);
	(* все поля в requires/ensures контракта заглушки есть в её записях; иначе T.Fail *)
		VAR i: INTEGER; t: T.Type;
	BEGIN
		IF c = NIL THEN RETURN END;
		FOR i := 0 TO c.requires.len - 1 DO IF T.Ok() THEN t := FieldType(c.requires.Get(i)(A.Expr), params, rt, A.NewNames()) END END;
		FOR i := 0 TO c.ensures.len - 1 DO IF T.Ok() THEN t := FieldType(c.ensures.Get(i)(A.Expr), params, rt, A.NewNames()) END END;
		FOR i := 0 TO c.summaryEnsures.len - 1 DO
			IF T.Ok() THEN t := FieldType(c.summaryEnsures.Get(i)(A.Expr), params, rt, A.NewNames()) END
		END
	END FieldsOk;

	PROCEDURE ClauseWise (stub: StubModule; name: Str; pd: A.ProcDecl; params: A.List; constants: Map; rt: T.Type;
		typeNames: Map): A.Contract;
	(* контракт процедуры заглушки не строится целиком: по одному блоку (*@ *) (ObvStubGen пишет по предложению на блок);
		непригодный блок опускается, процедура остаётся. Опущенное ensures безопасно (клиент знает меньше), опущенное
		requires ослабляет проверку клиентов (предупреждение); оба — в stub.dropped (заметка клиента) *)
		VAR c, one: A.Contract; i: INTEGER; blk: A.Annotation; single: A.List; e: ObvErrors.Error; b: ObvStr.Builder;
	BEGIN
		c := C.NewContract();
		FOR i := 0 TO pd.annotations.len - 1 DO
			blk := pd.annotations.Get(i)(A.Annotation);
			single := A.NewList(); single.Add(blk);
			one := C.BuildContract(C.Cat3(name^, ".", pd.name^), single, params, stub.vars, constants,
				C.NewSet(), rt # NIL, typeNames, FALSE, stub.specs, NIL);
			IF T.Ok() THEN FieldsOk(one, params, rt) END;
			IF T.Ok() THEN
				c.requires.AddAll(one.requires); c.ensures.AddAll(one.ensures); c.summaryEnsures.AddAll(one.summaryEnsures);
				c.modular := c.modular OR one.modular; c.noCallback := c.noCallback OR one.noCallback;
				IF one.modifies # NIL THEN
					IF c.modifies = NIL THEN c.modifies := A.NewList() END;
					c.modifies.AddAll(one.modifies)
				END
			ELSE
				e := T.err; T.Reset();
				b := ObvStr.NewBuilder(); b.AddStr(pd.name); b.Add(" clause "); b.Int(i + 1);
				IF IsRequires(blk.content^) THEN
					b.Add(" (warning: requires not usable, callers are not checked against it)")
				ELSE b.Add(" (not usable, omitted: sound for callers)")
				END;
				stub.dropped.Put(b.Done()^, T.Box(e.msg))
			END
		END;
		RETURN c
	END ClauseWise;

	PROCEDURE GhostFields (anns: A.List; out: A.Names);
	(* (*@ ghost field T.f *) -> "T.f" *)
		VAR i, k, e, n: INTEGER; s: Str;
	BEGIN
		FOR i := 0 TO anns.len - 1 DO
			s := anns.Get(i)(A.Annotation).content; n := ObvStr.Len(s^);
			k := 0; WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
			IF (n > k + 6) & (ObvStr.Sub(s^, k, 6)^ = "ghost ") THEN
				INC(k, 6); WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
				IF (n > k + 6) & (ObvStr.Sub(s^, k, 6)^ = "field ") THEN
					INC(k, 6); WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
					e := k; WHILE (e < n) & ~ObvStr.IsSpace(s[e]) & (s[e] # ":") DO INC(e) END;
					IF e > k THEN out.Add(ObvStr.Sub(s^, k, e - k)) END
				END
			END
		END
	END GhostFields;

	PROCEDURE InitFields (anns: A.List; stub: StubModule);
	(* (*@ init field T.f: W1, W2 *) -> initFields "T.f", initWriters "W1,W2" *)
		VAR i, k, e, n: INTEGER; s: Str; b: ObvStr.Builder;
	BEGIN
		FOR i := 0 TO anns.len - 1 DO
			s := anns.Get(i)(A.Annotation).content; n := ObvStr.Len(s^);
			k := 0; WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
			IF (n > k + 11) & (ObvStr.Sub(s^, k, 5)^ = "init ") THEN
				INC(k, 5); WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
				IF (n > k + 6) & (ObvStr.Sub(s^, k, 6)^ = "field ") THEN
					INC(k, 6); WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
					e := k; WHILE (e < n) & ~ObvStr.IsSpace(s[e]) & (s[e] # ":") DO INC(e) END;
					IF e > k THEN
						stub.initFields.Add(ObvStr.Sub(s^, k, e - k));
						b := ObvStr.NewBuilder(); k := e; WHILE (k < n) & (ObvStr.IsSpace(s[k]) OR (s[k] = ":")) DO INC(k) END;
						WHILE k < n DO IF ~ObvStr.IsSpace(s[k]) THEN b.Char(s[k]) END; INC(k) END;
						stub.initWriters.Add(b.Done())
					END
				END
			END
		END
	END InitFields;

	PROCEDURE ReadOnlyField (m: A.Module; IN tf: ARRAY OF CHAR): BOOLEAN;
	(* tf = "T.f": тип T этого модуля — запись или указатель на запись, где f объявлено только для чтения (f-) *)
		VAR i, k: INTEGER; tn, fn: Str; td: A.TypeDecl; t: A.TypeExpr; fd: A.FieldDecl;
	BEGIN
		k := 0; WHILE (tf[k] # 0X) & (tf[k] # ".") DO INC(k) END;
		IF tf[k] # "." THEN RETURN FALSE END;
		tn := ObvStr.Sub(tf, 0, k); fn := ObvStr.Sub(tf, k + 1, ObvStr.Len(tf) - k - 1);
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl);
			IF td.name^ = tn^ THEN
				t := td.type; IF t IS A.PointerType THEN t := t(A.PointerType).target END;
				IF t IS A.RecordType THEN
					FOR k := 0 TO t(A.RecordType).fields.len - 1 DO
						fd := t(A.RecordType).fields.Get(k)(A.FieldDecl);
						IF (fd.name^ = fn^) & fd.readOnly THEN RETURN TRUE END
					END
				END
			END
		END;
		RETURN FALSE
	END ReadOnlyField;

	PROCEDURE MethodKinds (anns: A.List; out: Map);
	(* (*@ method: open T_M *) / (*@ method: closed T_M *) *)
		VAR i, k, e, n: INTEGER; s, kind: Str;
	BEGIN
		FOR i := 0 TO anns.len - 1 DO
			s := anns.Get(i)(A.Annotation).content; n := ObvStr.Len(s^);
			k := 0; WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
			IF (n > k + 8) & (ObvStr.Sub(s^, k, 7)^ = "method:") THEN
				INC(k, 7); WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
				e := k; WHILE (e < n) & ~ObvStr.IsSpace(s[e]) DO INC(e) END;
				kind := ObvStr.Sub(s^, k, e - k);
				k := e; WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
				e := k; WHILE (e < n) & ~ObvStr.IsSpace(s[e]) DO INC(e) END;
				IF (e > k) & ((kind^ = "open") OR (kind^ = "closed")) THEN out.Put(ObvStr.Sub(s^, k, e - k)^, T.Box(kind)) END
			END
		END
	END MethodKinds;

	PROCEDURE ExportedInvariants (anns: A.List; stub: StubModule);
	(* (*@ exported invariant: P *) и следом, у инварианта на доверии, (*@ exported trusted: R *) *)
		VAR i, k, n: INTEGER; s: Str;
	BEGIN
		FOR i := 0 TO anns.len - 1 DO
			s := anns.Get(i)(A.Annotation).content; n := ObvStr.Len(s^);
			k := 0; WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
			IF (n > k + 19) & (ObvStr.Sub(s^, k, 19)^ = "exported invariant:") THEN
				INC(k, 19); WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
				WHILE (n > k) & ObvStr.IsSpace(s[n - 1]) DO DEC(n) END;
				stub.invariants.Add(ObvStr.Sub(s^, k, n - k)); stub.invReasons.Add(ObvStr.New(""))
			ELSIF (n > k + 17) & (ObvStr.Sub(s^, k, 17)^ = "exported trusted:") & (stub.invReasons.len > 0) THEN
				INC(k, 17); WHILE (k < n) & ObvStr.IsSpace(s[k]) DO INC(k) END;
				WHILE (n > k) & ObvStr.IsSpace(s[n - 1]) DO DEC(n) END;
				stub.invReasons.Set(stub.invReasons.len - 1, ObvStr.Sub(s^, k, n - k))
			END
		END
	END ExportedInvariants;

	PROCEDURE (l: Loader) LoadImpl (name, path: Str; m: A.Module): StubModule, NEW;
		VAR b: ObvStr.Builder; stub: StubModule; public: BOOLEAN;
			constants, types, typeNames: Map; i, j, k: INTEGER; alias, real: Str; sub: StubModule;
			key: ObvMap.Key; v: ANYPTR; x: LONGINT; drop: Drop; before: A.List; known: BOOLEAN;
			cd: A.ConstDecl; td: A.TypeDecl; vd: A.VarDecl; pd: A.ProcDecl; prm: A.Param; cv: C.ConstValue;
			t, pt, rt: T.Type; params: A.List; contract: A.Contract; pi: C.ProcInfo; saved: ObvErrors.Error; ptp: T.Proc;
	BEGIN
		NEW(stub); stub.name := name; stub.path := path;
		stub.constants := ObvMap.New(); stub.types := ObvMap.New(); stub.vars := ObvMap.New(); stub.procs := ObvMap.New();
		stub.records := A.NewList(); stub.dropped := ObvMap.New(); stub.notes := A.NewList(); stub.specs := ObvMap.New(); stub.lemmas := A.NewList();
		stub.methods := ObvMap.New(); IF m.annotations # NIL THEN MethodKinds(m.annotations, stub.methods) END;
		stub.ghosts := A.NewNames(); IF m.annotations # NIL THEN GhostFields(m.annotations, stub.ghosts) END;
		stub.invariants := A.NewNames(); stub.invReasons := A.NewNames();
		IF m.annotations # NIL THEN ExportedInvariants(m.annotations, stub) END;
		stub.initFields := A.NewNames(); stub.initWriters := A.NewNames(); IF m.annotations # NIL THEN InitFields(m.annotations, stub) END;
		FOR i := 0 TO stub.initFields.len - 1 DO
			IF ~ReadOnlyField(m, stub.initFields.Get(i)^) THEN
				b := ObvStr.NewBuilder(); b.Add("stub "); b.AddStr(name); b.Add(": init field "); b.AddStr(stub.initFields.Get(i));
				b.Add(" is not a read-only exported field (f-) of a record type of this module"); T.FailB(b, 0, 0); RETURN stub
			END
		END;
		public := m.isDefinition;
		constants := ObvMap.New(); types := ObvMap.New();
		FOR i := 0 TO m.importAliases.len - 1 DO
			alias := m.importAliases.Get(i); real := m.importReals.Get(i);
			IF real^ # "SYSTEM" THEN
				sub := l.Load(real);
				IF ~T.Ok() THEN
					saved := T.err; T.Reset();
					b := ObvStr.NewBuilder(); b.AddStr(real); b.Add(": "); b.AddStr(saved.msg);
					stub.notes.Add(T.Box(b.Done())); sub := NIL
				END;
				IF sub # NIL THEN
					FOR j := 0 TO sub.constants.Slots() - 1 DO
						IF sub.constants.At(j, key, v, x) THEN constants.Put(C.Cat3(alias^, ".", key^)^, v) END
					END;
					FOR j := 0 TO sub.types.Slots() - 1 DO
						IF sub.types.At(j, key, v, x) THEN types.Put(C.Cat3(alias^, ".", key^)^, v) END
					END
				END
			END
		END;
		NEW(drop); drop.stub := stub;
		FOR i := 0 TO m.consts.len - 1 DO
			cd := m.consts.Get(i)(A.ConstDecl);
			C.constTypes := types; cv := C.ConstEval(cd.expr, constants); C.constTypes := NIL;
			IF T.Ok() THEN constants.Put(cd.name^, cv) ELSE DropErr(stub, cd.name) END
		END;
		IF ~public THEN
			FOR i := 0 TO m.types.len - 1 DO HidePrivate(m.types.Get(i)(A.TypeDecl).type) END
		END;
		before := A.NewList();
		FOR i := 0 TO types.Slots() - 1 DO IF types.At(i, key, v, x) THEN before.Add(v) END END;
		C.ResolveTypeSection(m.types, types, constants, C.Cat(name^, ".")^, drop);
		FOR i := 0 TO types.Slots() - 1 DO
			IF types.At(i, key, v, x) THEN
				known := FALSE; FOR j := 0 TO before.len - 1 DO IF before.Get(j) = v THEN known := TRUE END END;
				IF ~known THEN AddRecords(stub, v(T.Type)) END
			END
		END;
		FOR i := 0 TO m.consts.len - 1 DO
			cd := m.consts.Get(i)(A.ConstDecl);
			IF (public OR cd.exported) & constants.Has(cd.name^) THEN stub.constants.Put(cd.name^, constants.Get(cd.name^)) END
		END;
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl);
			IF (public OR td.exported) & types.Has(td.name^) THEN stub.types.Put(td.name^, types.Get(td.name^)) END
		END;
		FOR i := 0 TO m.vars.len - 1 DO
			vd := m.vars.Get(i)(A.VarDecl);
			IF public OR vd.exported THEN
				t := C.ResolveTypeExpr(vd.type, types, constants, FALSE, C.Cat3(name^, ".", vd.name^), NIL);
				IF T.Ok() THEN
					AddRecords(stub, t);
					stub.vars.Put(vd.name^, C.NewVar(vd.name, t, vd.line, vd.col, TRUE))
				ELSE DropErr(stub, vd.name)
				END
			END
		END;
		typeNames := ObvMap.New();	(* имена типов контрактов (IS): свои и импортированные M.T, значение — тип (C.FoldIs) *)
		FOR i := 0 TO types.Slots() - 1 DO IF types.At(i, key, v, x) THEN typeNames.Put(key^, v) END END;
		known := FALSE;	(* функции спецификаций (ObvStubGen переносит функции Formal.Pure, на которые ссылаются контракты) *)
		FOR i := 0 TO m.procs.len - 1 DO IF m.procs.Get(i)(A.ProcDecl).annotations.len > 0 THEN known := TRUE END END;
		FOR i := 0 TO m.types.len - 1 DO IF m.types.Get(i)(A.TypeDecl).annotations.len > 0 THEN known := TRUE END END;
		IF known & (specHook # NIL) THEN
			stub.specs := specHook(m, types, constants); IF ~T.Ok() THEN RETURN stub END;
			FOR i := 0 TO stub.specs.Slots() - 1 DO
				IF stub.specs.At(i, key, v, x) THEN v(C.SpecFunction).imported := TRUE END
			END;
			IF lemmaHook # NIL THEN stub.lemmas := lemmaHook(m, types, constants, stub.specs); IF ~T.Ok() THEN RETURN stub END END
		END;
		FOR i := 0 TO m.types.len - 1 DO	(* контракт процедурного типа: (*@ requires/ensures *) перед типом (ObvStubGen, Formal.Contract) *)
			td := m.types.Get(i)(A.TypeDecl);
			IF (td.annotations.len > 0) & types.Has(td.name^) & (types.Get(td.name^) IS T.Proc) THEN
				ptp := types.Get(td.name^)(T.Proc);
				IF ptp.contract = NIL THEN
					ptp.consts := constants;
					IF ptp.name^ = "PROCEDURE" THEN ptp.name := C.Cat3(name^, ".", td.name^) END;	(* имя в сообщениях о подтипизации *)
					ptp.contract := C.BuildContract(C.Cat3(name^, ".", td.name^), td.annotations, ptp.params, C.NewSet(), constants,
						C.NewSet(), ptp.ret # NIL, typeNames, FALSE, stub.specs, NIL);
					IF ~T.Ok() THEN DropErr(stub, td.name); ptp.contract := NIL END
				END
			END
		END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF public OR pd.exported THEN
				params := A.NewList();
				k := 0;
				WHILE T.Ok() & (k < pd.params.len) DO
					prm := pd.params.Get(k)(A.Param);
					b := ObvStr.NewBuilder(); b.AddStr(name); b.Char("."); b.AddStr(pd.name); b.Char("."); b.AddStr(prm.name);
					pt := C.ResolveTypeExpr(prm.type, types, constants, TRUE, b.Done(), NIL);
					IF T.Ok() THEN params.Add(T.NewParam(prm.name, pt, prm.byVar, prm.line, prm.col)); params.Get(params.len - 1)(T.Param).inMode := prm.inMode END;
					INC(k)
				END;
				rt := NIL;
				IF T.Ok() & (pd.returnType # NIL) THEN
					b := ObvStr.NewBuilder(); b.AddStr(name); b.Char("."); b.AddStr(pd.name); b.Add(".result");
					rt := C.ResolveTypeExpr(pd.returnType, types, constants, FALSE, b.Done(), NIL)
				END;
				contract := NIL;
				IF T.Ok() THEN
					contract := C.BuildContract(C.Cat3(name^, ".", pd.name^), pd.annotations, params, stub.vars, constants,	(* и переменные заглушки (TASK.md 16): ObvSema переименует в M.x *)
						C.NewSet(), rt # NIL, typeNames, FALSE, stub.specs, NIL);
					IF T.Ok() THEN FieldsOk(contract, params, rt) END;
					IF ~T.Ok() THEN T.Reset(); contract := ClauseWise(stub, name, pd, params, constants, rt, typeNames) END
				END;
				IF T.Ok() THEN
					pi := C.NewProcInfo(pd.name, pd.line, pd.col);
					pi.params := params; pi.ret := rt; pi.consts := constants; pi.types := types; pi.contract := contract;
					pi.isImported := TRUE;
					stub.procs.Put(pd.name^, pi)
				ELSE DropErr(stub, pd.name)
				END
			END
		END;
		RETURN stub
	END LoadImpl;

	PROCEDURE Contains (s: Str; IN pat: ARRAY OF CHAR): BOOLEAN;
		VAR i, k: INTEGER;
	BEGIN
		IF s = NIL THEN RETURN FALSE END;
		i := 0;
		WHILE s[i] # 0X DO
			k := 0; WHILE (pat[k] # 0X) & (s[i + k] = pat[k]) DO INC(k) END;
			IF pat[k] = 0X THEN RETURN TRUE END;
			INC(i)
		END;
		RETURN FALSE
	END Contains;

	PROCEDURE (l: Loader) Load* (name: Str): StubModule, NEW;
	(** load: NIL — нет заглушки (или цикл импорта); ошибка — T.Fail. *)
		VAR path, path2, text, text0: Str; stub: StubModule; saved: BOOLEAN; v: ANYPTR; dir: INTEGER; m, m2: A.Module;
	BEGIN
		IF l.cache.Has(name^) THEN
			v := l.cache.Get(name^); IF v = NIL THEN RETURN NIL ELSE RETURN v(StubModule) END
		END;
		IF l.loading.Has(name^) THEN RETURN NIL END;
		path := l.Find(name^, 0, text, dir);
		IF path = NIL THEN l.cache.Put(name^, NIL); RETURN NIL END;
		IF ~ParseStub(name, path, text, m) THEN RETURN NIL END;
		text0 := text;
		path2 := l.Find(name^, dir + 1, text, dir);
		WHILE path2 # NIL DO
			IF ~ParseStub(name, path2, text, m2) THEN RETURN NIL END;
			Merge(m, m2);
			path2 := l.Find(name^, dir + 1, text, dir)
		END;
		l.loading.Put(name^, NIL);
		saved := C.lenientFields; C.lenientFields := TRUE;
		stub := l.LoadImpl(name, path, m);
		C.lenientFields := saved;
		IF l.loading.Delete(name^) THEN END;
		IF ~T.Ok() THEN RETURN NIL END;
		stub.generated := Contains(text0, "scripts/cp_stubgen.py");
		l.cache.Put(name^, stub);
		RETURN stub
	END Load;

END ObvStubs.
