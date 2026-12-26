MODULE BbfwStore;
(* TASK.md 16.6 stage 5 (docs/findings/bbfw_stores.md): Internalize(Externalize(a)) = a for TextModels.Attributes
	(Text/Mod/Models.cp 331-369, active_bb main-obx).  Ghost abstraction of the file: a stream of INTEGER cells,
	one cell per Write* call (the byte layout is the framework's business; what matters is what each Write keeps of
	its argument): WriteInt/WriteVersion keep the value, WriteXInt keeps SHORT(x) (16 bits, sign-extended),
	WriteXChar keeps SHORT(ch) (the low byte), WriteSet keeps the set (a cell of its own array: the SMT encoding has
	no SET <-> INTEGER).  Typeface is reduced to one character and 0X (faceLen = 2), --unroll 4 covers the string loops.  Externalize/Internalize, Writer/Reader
	WriteXString/ReadXString are copies; Fonts.dir.This is a constructor keeping its arguments.  Proved: round trip
	of an Attributes whose typeface is Latin-1 and weight a SHORTINT (RoundTrip).  FAIL: a typeface with a character
	above 0FFX does not come back (RoundTripWide) -- WriteXString writes SHORT(ch). *)
	IMPORT F := Formal;

	CONST
		N = 16; faceLen = 2;
		maxAttrVersion = 0;

	TYPE
		Typeface = ARRAY faceLen OF CHAR;
		Stream = POINTER TO RECORD cell: ARRAY N OF INTEGER; set: ARRAY N OF SET; len: INTEGER END;
		Writer = RECORD rider: Stream END;
		Reader = RECORD rider: Stream; pos: INTEGER; cancelled: BOOLEAN END;

		Font = POINTER TO RECORD typeface: Typeface; size: INTEGER; style: SET; weight: INTEGER END;
		Attributes = POINTER TO RECORD init: BOOLEAN; color: INTEGER; font: Font; offset: INTEGER END;

	(* the ghost file *)

	PROCEDURE (VAR wr: Writer) Put (x: INTEGER), NEW;
	BEGIN
		IF F.check THEN F.Requires((wr.rider # NIL) & (wr.rider.len >= 0) & (wr.rider.len < N));
			F.Ensures(wr.rider.len = F.OldInt(wr.rider.len) + 1)
		END;
		wr.rider.cell[wr.rider.len] := x; INC(wr.rider.len)
	END Put;

	PROCEDURE (VAR rd: Reader) Get (OUT x: INTEGER), NEW;
	BEGIN
		IF F.check THEN F.Requires((rd.rider # NIL) & (rd.pos >= 0) & (rd.pos < N));
			F.Ensures(rd.pos = F.OldInt(rd.pos) + 1)
		END;
		x := rd.rider.cell[rd.pos]; INC(rd.pos)
	END Get;

	PROCEDURE Short (x: INTEGER): INTEGER;	(* SHORT(x) to SHORTINT and back *)
		VAR y: INTEGER;
	BEGIN
		y := x MOD 65536; IF y >= 32768 THEN y := y - 65536 END;
		RETURN y
	END Short;

	PROCEDURE (VAR wr: Writer) WriteInt (x: INTEGER), NEW;
	BEGIN IF F.check THEN F.Requires((wr.rider # NIL) & (wr.rider.len >= 0) & (wr.rider.len < N)) END; wr.Put(x)
	END WriteInt;

	PROCEDURE (VAR wr: Writer) WriteVersion (v: INTEGER), NEW;
	BEGIN IF F.check THEN F.Requires((wr.rider # NIL) & (wr.rider.len >= 0) & (wr.rider.len < N)) END; wr.Put(v)
	END WriteVersion;

	PROCEDURE (VAR wr: Writer) WriteXInt (x: INTEGER), NEW;
	BEGIN IF F.check THEN F.Requires((wr.rider # NIL) & (wr.rider.len >= 0) & (wr.rider.len < N)) END; wr.Put(Short(x))
	END WriteXInt;

	PROCEDURE (VAR wr: Writer) WriteSet (x: SET), NEW;
	BEGIN
		IF F.check THEN F.Requires((wr.rider # NIL) & (wr.rider.len >= 0) & (wr.rider.len < N)) END;
		wr.rider.set[wr.rider.len] := x; wr.Put(0)
	END WriteSet;

	PROCEDURE (VAR wr: Writer) WriteXChar (x: CHAR), NEW;
	BEGIN IF F.check THEN F.Requires((wr.rider # NIL) & (wr.rider.len >= 0) & (wr.rider.len < N)) END; wr.Put(ORD(x) MOD 256)	(* c := SHORT(x); WriteByte(c) *)
	END WriteXChar;

	PROCEDURE (VAR wr: Writer) WriteSChar0, NEW;
	BEGIN IF F.check THEN F.Requires((wr.rider # NIL) & (wr.rider.len >= 0) & (wr.rider.len < N)) END; wr.Put(0)
	END WriteSChar0;

	(* Stores.Writer.WriteXString *)
	PROCEDURE (VAR wr: Writer) WriteXString (IN x: Typeface), NEW;
		VAR i: INTEGER; ch: CHAR;
	BEGIN
		i := 0; ch := x[0]; WHILE ch # 0X DO wr.WriteXChar(ch); INC(i); ch := x[i] END;
		wr.WriteSChar0
	END WriteXString;

	PROCEDURE (VAR rd: Reader) ReadInt (OUT x: INTEGER), NEW;
	BEGIN IF F.check THEN F.Requires((rd.rider # NIL) & (rd.pos >= 0) & (rd.pos < N)) END; rd.Get(x)
	END ReadInt;

	PROCEDURE (VAR rd: Reader) ReadXInt (OUT x: INTEGER), NEW;
	BEGIN IF F.check THEN F.Requires((rd.rider # NIL) & (rd.pos >= 0) & (rd.pos < N)) END; rd.Get(x)
	END ReadXInt;

	PROCEDURE (VAR rd: Reader) ReadSet (OUT x: SET), NEW;
		VAR i: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((rd.rider # NIL) & (rd.pos >= 0) & (rd.pos < N)) END;
		x := rd.rider.set[rd.pos]; rd.Get(i)
	END ReadSet;

	PROCEDURE (VAR rd: Reader) ReadXChar (OUT x: CHAR), NEW;
		VAR i: INTEGER;
	BEGIN IF F.check THEN F.Requires((rd.rider # NIL) & (rd.pos >= 0) & (rd.pos < N)) END; rd.Get(i); x := CHR(i MOD 256)
	END ReadXChar;

	PROCEDURE (VAR rd: Reader) ReadVersion (min, max: INTEGER; OUT version: INTEGER), NEW;
	BEGIN
		IF F.check THEN F.Requires((rd.rider # NIL) & (rd.pos >= 0) & (rd.pos < N)) END;
		rd.Get(version);
		IF (version < min) OR (version > max) THEN rd.cancelled := TRUE END
	END ReadVersion;

	(* Stores.Reader.ReadXString *)
	PROCEDURE (VAR rd: Reader) ReadXString (OUT x: Typeface), NEW;
		VAR i: INTEGER; ch: CHAR;
	BEGIN
		i := 0; REPEAT rd.ReadXChar(ch); x[i] := ch; INC(i) UNTIL ch = 0X
	END ReadXString;

	(* Fonts.dir.This *)
	PROCEDURE This (IN face: Typeface; size: INTEGER; style: SET; weight: INTEGER): Font;
		VAR f: Font;
	BEGIN
		NEW(f); f.typeface := face; f.size := size; f.style := style; f.weight := weight;
		RETURN f
	END This;

	(* TextModels.Attributes.Internalize (Store.Internalize^ and Stores.Report left out) *)
	PROCEDURE (a: Attributes) Internalize (VAR rd: Reader), NEW;
		VAR thisVersion: INTEGER;
			fprint: INTEGER; face: Typeface; size: INTEGER; style: SET; weight: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((rd.rider # NIL) & (rd.pos >= 0) & (rd.pos <= N - 9)) END;
		ASSERT(~a.init, 20); a.init := TRUE;
		IF rd.cancelled THEN RETURN END;
		rd.ReadVersion(0, maxAttrVersion, thisVersion);
		IF rd.cancelled THEN RETURN END;
		rd.ReadInt(a.color);
		rd.ReadInt(fprint);
		rd.ReadXString(face); rd.ReadInt(size); rd.ReadSet(style); rd.ReadXInt(weight);
		a.font := This(face, size, style, weight);
		rd.ReadInt(a.offset)
	END Internalize;

	(* TextModels.Attributes.Externalize *)
	PROCEDURE (a: Attributes) Externalize (VAR wr: Writer), NEW;
		VAR f: Font;
	BEGIN
		IF F.check THEN F.Requires((wr.rider # NIL) & (wr.rider.len >= 0) & (wr.rider.len <= N - 9) & (a.font # NIL)
			& (a.font.typeface[faceLen - 1] = 0X)) END;
		ASSERT(a.init, 20);
		wr.WriteVersion(maxAttrVersion);
		wr.WriteInt(a.color);
		f := a.font;
		wr.WriteInt(0);
		wr.WriteXString(f.typeface); wr.WriteInt(f.size); wr.WriteSet(f.style); wr.WriteXInt(f.weight);
		wr.WriteInt(a.offset)
	END Externalize;

	PROCEDURE RoundTrip* (a: Attributes);
		VAR wr: Writer; rd: Reader; b: Attributes; s: Stream;
	BEGIN
		ASSERT((a # NIL) & a.init & (a.font # NIL)
			& (a.font.typeface[0] <= 0FFX)
			& (a.font.typeface[faceLen - 1] = 0X)
			& (a.font.weight >= -32768) & (a.font.weight < 32768), 20);
		NEW(s); s.len := 0; wr.rider := s;
		a.Externalize(wr);
		rd.rider := s; rd.pos := 0; rd.cancelled := FALSE;
		NEW(b); b.init := FALSE;
		b.Internalize(rd);
		ASSERT(~rd.cancelled & (b.color = a.color) & (b.offset = a.offset), 100);
		ASSERT((b.font.size = a.font.size) & (b.font.style = a.font.style) & (b.font.weight = a.font.weight), 101);
		ASSERT(b.font.typeface[0] = a.font.typeface[0], 102)
	END RoundTrip;

	PROCEDURE RoundTripWide* (a: Attributes);
		VAR wr: Writer; rd: Reader; b: Attributes; s: Stream;
	BEGIN
		ASSERT((a # NIL) & a.init & (a.font # NIL) & (a.font.typeface[faceLen - 1] = 0X)
			& (a.font.weight >= -32768) & (a.font.weight < 32768), 20);
		NEW(s); s.len := 0; wr.rider := s;
		a.Externalize(wr);
		rd.rider := s; rd.pos := 0; rd.cancelled := FALSE;
		NEW(b); b.init := FALSE;
		b.Internalize(rd);
		ASSERT(b.font.typeface[0] = a.font.typeface[0], 110)
	END RoundTripWide;

END BbfwStore.
