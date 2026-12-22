MODULE Obv_devJson;
(** Json из active_bb (BSD-2): разбор и запись образца кэша лемм.
	Образец Obv_dev/Rsrc/lemma-cache.json — настоящий кэш Python
	(proof_cli на examples/binary_search_goal114.json; доказательство
	урезано до глубины 40 — у JsonWrite предел вложенности 64),
	записанный json.dumps(sort_keys=True, separators=(",", ":")).
	Запись разобранного дерева должна совпасть с ним байт в байт. *)

	IMPORT UnitAssert, JsonBase, JsonDom, ObvBuf, ObvJsonIo;

	CONST
		sample = "Obv_dev/Rsrc/lemma-cache.json";
		outFile = "Obv_dev/Rsrc/lemma-cache.out.json";

	PROCEDURE TestParseLemmaCache*;
		VAR b: ObvBuf.Buffer; root, n: JsonDom.Node; v: INTEGER; s: JsonBase.pchar; len: INTEGER;
	BEGIN
		b := ObvBuf.New();
		UnitAssert.True(ObvJsonIo.ReadFile(sample, b), "файл прочитан");
		UnitAssert.EqualInt(0, ObvJsonIo.Parse(b, root), "разобран");
		n := JsonDom.Lookup(root, "version");
		UnitAssert.True(JsonDom.GetInt(n, v) & (v = 2), "version = 2");
		n := JsonDom.Lookup(JsonDom.Lookup(root, "versions"), "kernel");
		UnitAssert.True(JsonDom.GetString(n, s, len) & (len = 1) & (s[0] = "1"), "versions.kernel");
		n := JsonDom.Lookup(JsonDom.Lookup(root, "closed_lemmas"), "lemma_sorted_prefix");
		UnitAssert.EqualInt(JsonDom.null, JsonDom.Lookup(n, "proof").typ, "proof: null");
		UnitAssert.True(JsonDom.CountNodes(root) > 100, "дерево не пустое")
	END TestParseLemmaCache;

	PROCEDURE TestRoundTripByteIdentical*;
		VAR b, c, d: ObvBuf.Buffer; root: JsonDom.Node;
	BEGIN
		b := ObvBuf.New(); c := ObvBuf.New(); d := ObvBuf.New();
		UnitAssert.True(ObvJsonIo.ReadFile(sample, b), "файл прочитан");
		UnitAssert.EqualInt(0, ObvJsonIo.Parse(b, root), "разобран");
		ObvJsonIo.Canonical(root, c);
		UnitAssert.EqualInt(b.len, c.len, "длина");
		UnitAssert.True(c.Equals(b.data^), "байт в байт");
		UnitAssert.True(ObvJsonIo.WriteFile(outFile, c.data^, c.len), "записан");
		UnitAssert.True(ObvJsonIo.ReadFile(outFile, d), "перечитан");
		UnitAssert.True(d.Equals(b.data^), "файл совпал")
	END TestRoundTripByteIdentical;

END Obv_devJson.
