MODULE Obv_devMain;
(** Точка входа тестов Obv_dev: импорт загружает все тестовые модули,
	после чего UnitRunner.Run Obv_dev находит их в загруженном мире:
		Obv_devMain.Load
		UnitRunner.Run Obv_dev quit
	(так делает bin/obv test). *)

	IMPORT Meta, UnitAssert, Obv_devBuf, Obv_devMap, Obv_devProc, Obv_devJson, Obv_devFront, Obv_devSema, Obv_devVc, Obv_devProof, Obv_devBig, Obv_devFarkas, Obv_devLemma, Obv_devAlethe;

	PROCEDURE Load*;
	END Load;

	PROCEDURE TestAllLoaded*;
		VAR m: Meta.Item;
	BEGIN
		Meta.Lookup("Obv_devProc", m);
		UnitAssert.True(m.Valid(), "тестовые модули загружены")
	END TestAllLoaded;

END Obv_devMain.
