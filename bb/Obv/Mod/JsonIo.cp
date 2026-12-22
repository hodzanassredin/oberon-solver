MODULE ObvJsonIo;
(** Файлы и JSON поверх подсистемы Json (JsonDom, JsonWrite):
	чтение/запись файла целиком в ObvBuf и каноническая запись дерева
	JsonDom в вид json.dumps(sort_keys=True, separators=(",", ":")) —
	так кэш лемм Python и порт сравниваются байт в байт.
	Ограничения: ключи пишутся в порядке документа (вход уже отсортирован),
	вещественные числа и не-ASCII строки побайтно не сверяются (M7). *)

	IMPORT S := SYSTEM, Files, JsonBase, JsonDom, JsonWrite, ObvBuf;

	PROCEDURE Split (IN path: ARRAY OF CHAR; OUT loc: Files.Locator; OUT name: Files.Name);
		VAR i, k: INTEGER; dir: ARRAY 1024 OF CHAR;
	BEGIN
		k := -1; i := 0;
		WHILE path[i] # 0X DO IF path[i] = "/" THEN k := i END; INC(i) END;
		IF k < 0 THEN loc := Files.dir.This(""); name := path$
		ELSE
			dir := path$; dir[k] := 0X;
			IF k = 0 THEN dir := "/" END;
			loc := Files.dir.This(dir);
			i := 0; WHILE path[k + 1 + i] # 0X DO name[i] := path[k + 1 + i]; INC(i) END; name[i] := 0X
		END
	END Split;

	PROCEDURE IsDir* (IN path: ARRAY OF CHAR): BOOLEAN;
	(** path — существующий каталог (Files.dir.LocList родителя). *)
		VAR loc: Files.Locator; name: Files.Name; l: Files.LocInfo;
	BEGIN
		Split(path, loc, name);
		IF name = "" THEN RETURN TRUE END;
		l := Files.dir.LocList(loc);
		WHILE (l # NIL) & (l.name # name) DO l := l.next END;
		RETURN l # NIL
	END IsDir;

	PROCEDURE ReadFile* (IN path: ARRAY OF CHAR; out: ObvBuf.Buffer): BOOLEAN;
	(** Дописать в out содержимое файла. *)
		VAR loc: Files.Locator; name: Files.Name; f: Files.File; r: Files.Reader;
			bytes: POINTER TO ARRAY OF BYTE; n: INTEGER;
	BEGIN
		ASSERT(out # NIL, 20);
		Split(path, loc, name);
		f := Files.dir.Old(loc, name, Files.shared);
		IF f = NIL THEN RETURN FALSE END;
		n := SHORT(f.Length());
		IF n > 0 THEN
			NEW(bytes, n); r := f.NewReader(NIL); r.SetPos(0); r.ReadBytes(bytes^, 0, n);
			out.AddAddr(S.ADR(bytes[0]), n)
		END;
		f.Close;
		RETURN TRUE
	END ReadFile;

	PROCEDURE WriteFile* (IN path: ARRAY OF CHAR; IN data: ARRAY OF SHORTCHAR; len: INTEGER): BOOLEAN;
		VAR loc: Files.Locator; name: Files.Name; f: Files.File; w: Files.Writer;
			bytes: POINTER TO ARRAY OF BYTE; res: INTEGER;
	BEGIN
		ASSERT((len >= 0) & (len <= LEN(data)), 20);
		Split(path, loc, name);
		f := Files.dir.New(loc, Files.dontAsk);
		IF f = NIL THEN RETURN FALSE END;
		IF len > 0 THEN
			NEW(bytes, len); S.MOVE(S.ADR(data[0]), S.ADR(bytes[0]), len);
			w := f.NewWriter(NIL); w.SetPos(0); w.WriteBytes(bytes^, 0, len)
		END;
		f.Flush; f.Register(name, "", Files.dontAsk, res); f.Close;
		RETURN res = 0
	END WriteFile;

	PROCEDURE Bytes (p: JsonBase.pchar; n: INTEGER; VAR tmp: ObvBuf.Buffer);
	BEGIN
		tmp.Clear;
		IF n > 0 THEN tmp.AddAddr(S.VAL(S.ADDRESS, p), n) END
	END Bytes;

	PROCEDURE Emit (n: JsonDom.Node; w: JsonWrite.Writer; VAR tmp: ObvBuf.Buffer);
		VAR c: JsonDom.Node;
	BEGIN
		IF n.typ = JsonDom.obj THEN
			w.BeginObj();
			c := n.firstChild;
			WHILE c # NIL DO
				Bytes(c.key, c.keyLen, tmp); w.KeyS(tmp.data^);
				Emit(c, w, tmp); c := c.next
			END;
			w.EndObj()
		ELSIF n.typ = JsonDom.arr THEN
			w.BeginArr();
			c := n.firstChild;
			WHILE c # NIL DO Emit(c, w, tmp); c := c.next END;
			w.EndArr()
		ELSIF n.typ = JsonDom.str THEN Bytes(n.sval, n.svalLen, tmp); w.StringS(tmp.data^)
		ELSIF n.typ = JsonDom.num THEN
			IF n.isInt THEN w.Int(n.ival) ELSE w.Real(n.rval) END
		ELSIF n.typ = JsonDom.bool THEN w.Bool(n.bval)
		ELSE ASSERT(n.typ = JsonDom.null, 100); w.Null()
		END
	END Emit;

	PROCEDURE Canonical* (root: JsonDom.Node; out: ObvBuf.Buffer);
	(** Дописать в out компактную запись дерева. *)
		VAR w: JsonWrite.Writer; tmp: ObvBuf.Buffer; data: POINTER TO ARRAY OF SHORTCHAR; len: INTEGER;
	BEGIN
		ASSERT(root # NIL, 20); ASSERT(out # NIL, 21);
		JsonWrite.New(w); w.compact := TRUE; tmp := ObvBuf.New();
		Emit(root, w, tmp);
		w.GetData(data, len);
		out.AddBytes(data, 0, len)
	END Canonical;

	PROCEDURE Parse* (b: ObvBuf.Buffer; OUT root: JsonDom.Node): INTEGER;
	(** 0 — разобрано; иначе код ошибки JsonDom. *)
	BEGIN
		ASSERT(b # NIL, 20);
		IF b.len = 0 THEN root := NIL; RETURN -1 END;
		RETURN JsonDom.Parse(S.ADR(b.data[0]), b.len, root)
	END Parse;

END ObvJsonIo.
