# Покрытие active_bb модулями (диалект CP)

Сгенерировано `scripts/sweep/sweep.sh` (прогон от 2026-12-24); см. `active_bb.md`. Числа: proved / failed / unknown режима безопасности; SKIPPED — число пропущенных процедур.

| модуль | статус | безопасность: proved / failed / unknown или причина | SKIPPED | время | GUI |
|---|---|---|---|---|---|
| Actor/ModActive/Dense.cp | проверен | 83 / 21 / 37 | 22 | 16s |  |
| Actor/ModActive/FileJournal.cp | проверен | 70 / 36 / 21 | 9 | 76s |  |
| Actor/ModActive/Flow.cp | проверен | 164 / 38 / 56 | 0 | 23s |  |
| Actor/ModActive/Journal.cp | проверен | 109 / 9 / 56 | 1 | 41s |  |
| Actor/ModActive/KvJournal.cp | проверен | 100 / 16 / 57 | 9 | 100s |  |
| Actor/ModActive/Rx.cp | проверен | 243 / 15 / 2474 | 112 | 291s |  |
| Actor/ModActive/Seq.cp | проверен | 171 / 14 / 44 | 28 | 38s |  |
| Actor/ModActive/V.cp | проверен | 10 / 8 / 2 | 473 | 56s |  |
| Actor/ModActive/VDebug.cp | проверен | 29 / 10 / 11 | 20 | 50s |  |
| Actor/ModActive/VDebugView.cp | проверен | 3 / 7 / 3 | 25 | 52s | GUI |
| Actor/ModActive/VGrain.cp | проверен | 28 / 24 / 129 | 383 | 125s |  |
| Actor/ModActive/VHash.cp | проверен | 16 / 6 / 10 | 0 | 46s |  |
| Actor/ModActive/VJournal.cp | проверен | 54 / 32 / 12 | 22 | 141s |  |
| Actor/ModActive/VNet.cp | проверен | 18 / 9 / 113 | 47 | 111s |  |
| Actor/ModActive/VNetTcp.cp | проверен | 99 / 15 / 27 | 9 | 66s |  |
| Actor/ModActive/VOs.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VOs__Lin.cp | проверен | 1 / 2 / 2 | 2 | 0s |  |
| Actor/ModActive/VOs__Win.cp | проверен | 10 / 1 / 3 | 5 | 1s |  |
| Actor/ModActive/VPersist.cp | проверен | 118 / 21 / 47 | 57 | 61s |  |
| Actor/ModActive/VRemind.cp | проверен | 7 / 13 / 13 | 49 | 15s |  |
| Actor/ModActive/VSec.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VSim.cp | проверен | 103 / 32 / 12 | 36 | 750s |  |
| Actor/ModActive/VSimNet.cp | проверен | 8 / 3 / 15 | 0 | 0s |  |
| Actor/ModActive/VStream.cp | проверен | 31 / 4 / 9 | 44 | 49s |  |
| Actor/ModActive/VTask.cp | проверен | 125 / 26 / 8 | 106 | 84s |  |
| Actor/ModActive/VTls.cp | проверен | 33 / 7 / 7 | 76 | 54s |  |
| Actor/ModActive/VWindow.cp | проверен | 41 / 32 / 24 | 1 | 76s |  |
| Actor_dev/Mod/Atomic.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/Dense.cp | проверен | 256 / 63 / 109 | 2 | 120s |  |
| Actor_dev/Mod/DenseStress.cp | проверен | 18 / 9 / 15 | 8 | 60s |  |
| Actor_dev/Mod/DenseUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/DenseUnloadCode.cp | проверен | 0 / 1 / 2 | 0 | 1s |  |
| Actor_dev/Mod/Flow.cp | проверен | 933 / 330 / 49 | 3 | 263s |  |
| Actor_dev/Mod/GdbProbe.cp | проверен | 29 / 11 / 33 | 0 | 13s |  |
| Actor_dev/Mod/GrainUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/GrainUnloadCode.cp | проверен | 0 / 14 / 1 | 0 | 1s |  |
| Actor_dev/Mod/LayoutProbe.cp | проверен | 11 / 3 / 94 | 100 | 286s |  |
| Actor_dev/Mod/Rx.cp | проверен | 1123 / 533 / 633 | 11 | 710s |  |
| Actor_dev/Mod/Seq.cp | проверен | 312 / 107 / 42 | 3 | 138s |  |
| Actor_dev/Mod/Swap.cp | проверен | 151 / 0 / 153 | 0 | 103s |  |
| Actor_dev/Mod/SwapArr1.cp | проверен | 278 / 5 / 1 | 0 | 6s |  |
| Actor_dev/Mod/SwapArr2.cp | проверен | 268 / 14 / 1 | 0 | 6s |  |
| Actor_dev/Mod/SwapArr3.cp | проверен | 62 / 3 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapGrid1.cp | проверен | 0 / 0 / 0 | 13 | 7s |  |
| Actor_dev/Mod/SwapGrid2.cp | проверен | 0 / 0 / 0 | 13 | 4s |  |
| Actor_dev/Mod/SwapHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK1.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK2.cp | проверен | 24 / 0 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapMsg.cp | проверен | 0 / 2 / 2 | 0 | 0s |  |
| Actor_dev/Mod/SwapRx1.cp | проверен | 576 / 323 / 0 | 0 | 18s |  |
| Actor_dev/Mod/SwapRx2.cp | проверен | 576 / 323 / 0 | 0 | 19s |  |
| Actor_dev/Mod/SwapRx3.cp | проверен | 576 / 323 / 0 | 0 | 12s |  |
| Actor_dev/Mod/SwapSame.cp | проверен | 24 / 1 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapSameB.cp | проверен | 36 / 2 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSameUse.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSeq1.cp | проверен | 110 / 24 / 0 | 0 | 52s |  |
| Actor_dev/Mod/SwapSeq2.cp | проверен | 110 / 24 / 0 | 0 | 53s |  |
| Actor_dev/Mod/SwapV1.cp | проверен | 72 / 4 / 13 | 0 | 1s |  |
| Actor_dev/Mod/SwapV2.cp | проверен | 60 / 5 / 13 | 0 | 2s |  |
| Actor_dev/Mod/ThreadsLibc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/ThreadsProbe.cp | проверен | 67 / 17 / 7 | 14 | 37s |  |
| Actor_dev/Mod/V.cp | проверен | 112 / 11 / 24 | 22 | 65s |  |
| Actor_dev/Mod/VAnts.cp | проверен | 460 / 37 / 727 | 0 | 755s |  |
| Actor_dev/Mod/VAntsNet.cp | проверен | 14 / 12 / 1 | 75 | 58s |  |
| Actor_dev/Mod/VAntsStress.cp | проверен | 2 / 1 / 54 | 4 | 192s |  |
| Actor_dev/Mod/VAntsTest.cp | проверен | 18 / 5 / 23 | 2 | 21s |  |
| Actor_dev/Mod/VDebug.cp | проверен | 108 / 11 / 16 | 17 | 123s | GUI |
| Actor_dev/Mod/VDebugGui.cp | проверен | 14 / 4 / 4 | 1 | 6s | GUI |
| Actor_dev/Mod/VGrain.cp | проверен | 1262 / 38 / 19 | 24 | 192s |  |
| Actor_dev/Mod/VGrainLog.cp | проверен | 72 / 15 / 31 | 9 | 91s |  |
| Actor_dev/Mod/VGrainPar.cp | проверен | 1243 / 43 / 1081 | 18 | 194s |  |
| Actor_dev/Mod/VGrainStress.cp | проверен | 172 / 17 / 78 | 4 | 226s |  |
| Actor_dev/Mod/VJournal.cp | проверен | 440 / 37 / 34 | 13 | 117s |  |
| Actor_dev/Mod/VNet.cp | проверен | 188 / 14 / 22 | 9 | 71s |  |
| Actor_dev/Mod/VNetTcp.cp | проверен | 60 / 4 / 37 | 0 | 64s |  |
| Actor_dev/Mod/VNode.cp | проверен | 110 / 14 / 1 | 9 | 53s |  |
| Actor_dev/Mod/VOs.cp | проверен | 27 / 14 / 28 | 0 | 8s |  |
| Actor_dev/Mod/VPar.cp | проверен | 432 / 7 / 6 | 191 | 76s |  |
| Actor_dev/Mod/VPersist.cp | проверен | 455 / 54 / 1183 | 338 | 229s |  |
| Actor_dev/Mod/VProf.cp | проверен | 58 / 3 / 11 | 7 | 33s |  |
| Actor_dev/Mod/VProfBench.cp | проверен | 29 / 0 / 0 | 3 | 3s |  |
| Actor_dev/Mod/VProfBenchOn.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Actor_dev/Mod/VProfBenchSamp.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/VRemind.cp | проверен | 257 / 14 / 131 | 10 | 97s |  |
| Actor_dev/Mod/VRemindStress.cp | проверен | 6 / 3 / 2 | 20 | 14s |  |
| Actor_dev/Mod/VSim.cp | проверен | 413 / 9 / 111 | 5 | 99s |  |
| Actor_dev/Mod/VSimNet.cp | проверен | 62 / 9 / 22 | 6 | 43s |  |
| Actor_dev/Mod/VStream.cp | проверен | 169 / 14 / 12 | 19 | 48s |  |
| Actor_dev/Mod/VStress.cp | проверен | 475 / 36 / 22 | 11 | 122s |  |
| Actor_dev/Mod/VStressUtil.cp | проверен | 10 / 7 / 10 | 0 | 4s |  |
| Actor_dev/Mod/VSup.cp | проверен | 238 / 13 / 61 | 1 | 66s |  |
| Actor_dev/Mod/VTask.cp | проверен | 118 / 1 / 77 | 0 | 99s |  |
| Actor_dev/Mod/VTls.cp | проверен | 24 / 4 / 12 | 82 | 54s |  |
| Actor_dev/Mod/VTlsData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/VWindow.cp | проверен | 398 / 23 / 11 | 11 | 85s |  |
| Actor_dev/Mod/VWorkers.cp | проверен | 6 / 4 / 1 | 17 | 7s |  |
| Actor_dev/Mod/ZeroProbe.cp | проверен | 61 / 5 / 9 | 8 | 41s |  |
| Actor_dev/Mod64/VGui.cp | проверен | 35 / 1 / 9 | 2 | 3s |  |
| Aitools/Mod/ExportBlackBox.cp | проверен | 12 / 3 / 5 | 5 | 10s | GUI |
| Aitools/Mod/ImportCp.cp | проверен | 12 / 2 / 18 | 1 | 49s | GUI |
| Async/Mod64/WinSock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Async/Mod64Active/Computon.cp | проверен | 69 / 17 / 11 | 31 | 34s |  |
| Async/Mod64Active/Mpi.cp | проверен | 16 / 9 / 1 | 10 | 80s |  |
| Async/Mod64Active/Work.cp | проверен | 5 / 0 / 1 | 5 | 0s |  |
| Async/Mod64Active/WorkLin.cp | проверен | 18 / 0 / 2 | 10 | 1s |  |
| Async/ModActive/Chan.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Async/ModActive/Event.cp | проверен | 120 / 21 / 16 | 18 | 65s |  |
| Async/ModActive/IO.cp | проверен | 13 / 2 / 10 | 0 | 18s |  |
| Async/ModActive/Once.cp | проверен | 102 / 3 / 0 | 0 | 2s |  |
| Async/ModActive/Proto.cp | проверен | 95 / 30 / 21 | 9 | 34s |  |
| Async/ModActive/Select.cp | проверен | 115 / 18 / 19 | 14 | 33s |  |
| Async/ModActive/Stm.cp | проверен | 25 / 7 / 238 | 27 | 46s |  |
| Async_dev/Mod/Channels.cp | проверен | 217 / 20 / 104 | 0 | 61s |  |
| Async_dev/Mod/CtxChan.cp | проверен | 320 / 10 / 102 | 0 | 81s |  |
| Async_dev/Mod/CtxSleep.cp | проверен | 72 / 5 / 19 | 0 | 5s |  |
| Async_dev/Mod/Events.cp | проверен | 0 / 0 / 972 | 5 | 355s |  |
| Async_dev/Mod/IO.cp | проверен | 30 / 3 / 14 | 8 | 38s |  |
| Async_dev/Mod/Poller.cp | проверен | 33 / 9 / 77 | 5 | 109s |  |
| Async_dev/Mod/Protocol.cp | проверен | 70 / 10 / 55 | 0 | 39s |  |
| Async_dev/Mod/Stm.cp | проверен | 80 / 10 / 26 | 27 | 15s |  |
| Async_dev/Mod64/Bench.cp | проверен | 170 / 12 / 140 | 5 | 106s |  |
| Async_dev/Mod64/Computons.cp | проверен | 113 / 4 / 55 | 3 | 78s |  |
| Async_dev/Mod64/Mpi.cp | проверен | 27 / 1 / 13 | 0 | 9s |  |
| Async_dev/Mod64/Stacks.cp | проверен | 100 / 6 / 59 | 1 | 75s |  |
| Async_dev/Mod64/Workers.cp | проверен | 7 / 0 / 17 | 3 | 62s |  |
| Async_dev/Mod64Active/WinWorkers.cp | проверен | 5 / 0 / 13 | 5 | 1457s |  |
| Cas/Mod/Change.cp | проверен | 31 / 14 / 6 | 11 | 36s |  |
| Cas/Mod/Chunk.cp | проверен | 32 / 3 / 0 | 0 | 3s |  |
| Cas/Mod/Files.cp | проверен | 22 / 3 / 14 | 4 | 2s |  |
| Cas/Mod/Hash.cp | проверен | 115 / 7 / 46 | 1 | 207s |  |
| Cas/Mod/Store.cp | проверен | 83 / 4 / 7 | 0 | 3s |  |
| Cas/Mod/Tree.cp | проверен | 34 / 10 / 6 | 2 | 22s |  |
| Cas_dev/Mod/Bench.cp | проверен | 7 / 0 / 2 | 4 | 13s |  |
| Cas_dev/Mod/Change.cp | проверен | 28 / 6 / 46 | 0 | 3s |  |
| Cas_dev/Mod/Chunk.cp | проверен | 9 / 1 / 0 | 8 | 35s |  |
| Cas_dev/Mod/Hash.cp | проверен | 50 / 7 / 20 | 1 | 2s |  |
| Cas_dev/Mod/Store.cp | проверен | 130 / 9 / 71 | 1 | 28s |  |
| Cas_dev/Mod/Tree.cp | проверен | 28 / 5 / 17 | 9 | 53s |  |
| Check/Mod/CCallAlias.cp | проверен | 2 / 0 / 22 | 0 | 2s |  |
| Check/Mod/Callback64.cp | проверен | 0 / 2 / 1 | 2 | 0s |  |
| Check/Mod/Callback64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Callback64Native.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Callback64Probe.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Charts.cp | проверен | 209 / 3 / 534 | 16 | 73s | GUI |
| Check/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Check/Mod/CodeDataGap.cp | проверен | 12 / 0 / 4 | 0 | 0s |  |
| Check/Mod/Combo.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Compiler64.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Check/Mod/DialogGet.cp | проверен | 0 / 1 / 0 | 5 | 0s |  |
| Check/Mod/Elf64.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Elf64State.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Files64.cp | проверен | 7 / 1 / 2 | 0 | 1s |  |
| Check/Mod/HeapSpy.cp | проверен | 16 / 0 / 0 | 1 | 3s | GUI |
| Check/Mod/HeapSpyAuto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/HrKernel32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/HrTest.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/HrUser32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/InsistentActions.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Kernel2.cp | проверен | 30 / 1 / 0 | 3 | 30s |  |
| Check/Mod/Librarian.cp | проверен | 4 / 1 / 2 | 0 | 1s | GUI |
| Check/Mod/LinDrag64.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Check/Mod/LinDragAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinGtk3.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LinGtk3Auto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4.cp | проверен | 5 / 0 / 0 | 10 | 52s | GUI |
| Check/Mod/LinGtk4Auto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4Manual.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinGui64.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Check/Mod/LinGuiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinHeap64.cp | проверен | 4 / 1 / 0 | 6 | 1s |  |
| Check/Mod/LinMath64.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinPrinting.cp | проверен | 0 / 0 / 3 | 3 | 32s | GUI |
| Check/Mod/LinPrintingAuto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinScroll.cp | проверен | 0 / 0 / 0 | 1 | 2s | GUI |
| Check/Mod/LinScrollAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinSignalApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinSignals.cp | проверен | 10 / 4 / 8 | 1 | 3s |  |
| Check/Mod/LinTextDrag.cp | проверен | 0 / 0 / 2 | 1 | 1s | GUI |
| Check/Mod/LinTextDragAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LoaderBroken.cp | проверен | 0 / 1 / 0 | 0 | 1s |  |
| Check/Mod/LoaderDep.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Check/Mod/LoaderLegacy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LoaderPlugin.cp | заблокирован | процедура импорта `N.RtlLookupFunctionEntry` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/LoaderState.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Log.cp | проверен | 28 / 8 / 126 | 0 | 75s |  |
| Check/Mod/Loop.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Check/Mod/Math64.cp | проверен | 0 / 2 / 0 | 19 | 0s |  |
| Check/Mod/MaxMemory.cp | проверен | 13 / 0 / 1 | 0 | 1s |  |
| Check/Mod/MdiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/MdiColorAuto32.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/MdiFramework64.cp | проверен | 1 / 0 / 0 | 1 | 155s | GUI |
| Check/Mod/Multiline.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Check/Mod/Pe64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Pe64Dep.cp | проверен | 0 / 2 / 0 | 0 | 5s |  |
| Check/Mod/Pe64Main.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64MainGui.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64User32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResourceApi64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResources32.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/PeResources64.cp | проверен | 1 / 0 / 5 | 0 | 0s |  |
| Check/Mod/Position.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Check/Mod/RastersPng.cp | проверен | 3 / 1 / 2 | 2 | 0s | GUI |
| Check/Mod/RealFormat64.cp | проверен | 0 / 1 / 2 | 1 | 1s |  |
| Check/Mod/SandBox.cp | проверен | 2 / 1 / 1 | 2 | 2s |  |
| Check/Mod/Selectors.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/SymLinks.cp | проверен | 12 / 2 / 4 | 0 | 2s |  |
| Check/Mod/TestHr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/TimedExecute.cp | проверен | 0 / 0 / 3 | 0 | 1s |  |
| Check/Mod/Wheeler.cp | проверен | 350 / 2 / 4 | 0 | 13s | GUI |
| Check/Mod/WinApi64.cp | заблокирован | тип импорта `A.IMAGE_OPTIONAL_HEADER64` не выражен в заглушке |  |  |  |
| Check/Mod/WinBitmapLayout64.cp | проверен | 0 / 0 / 0 | 0 | 8s |  |
| Check/Mod/WinCFrames64.cp | проверен | 4 / 2 / 0 | 1 | 118s | GUI |
| Check/Mod/WinCFramesLayout64.cp | проверен | 0 / 0 / 0 | 0 | 9s |  |
| Check/Mod/WinClipboard64.cp | проверен | 2 / 1 / 1 | 3 | 89s | GUI |
| Check/Mod/WinClipboardConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinColor32.cp | проверен | 0 / 0 / 0 | 5 | 34s | GUI |
| Check/Mod/WinColor64.cp | проверен | 0 / 1 / 0 | 3 | 173s | GUI |
| Check/Mod/WinCtlLayout64.cp | проверен | 0 / 0 / 0 | 0 | 2s |  |
| Check/Mod/WinDrag64.cp | проверен | 4 / 3 / 15 | 9 | 239s | GUI |
| Check/Mod/WinDragConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinDragProbe64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/WinExternal64.cp | проверен | 0 / 0 / 1 | 3 | 24s | GUI |
| Check/Mod/WinExternalConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinFiles64.cp | проверен | 5 / 3 / 4 | 10 | 197s |  |
| Check/Mod/WinFilesLong64.cp | проверен | 5 / 3 / 4 | 16 | 175s |  |
| Check/Mod/WinFramework64.cp | проверен | 3 / 0 / 1 | 3 | 102s | GUI |
| Check/Mod/WinFrameworkAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinGui64.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Check/Mod/WinGuiConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinHeap64.cp | проверен | 5 / 2 / 3 | 6 | 109s | GUI |
| Check/Mod/WinHeapConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinKernel64.cp | проверен | 0 / 3 / 0 | 1 | 59s |  |
| Check/Mod/WinKernel64Recovery.cp | проверен | 0 / 4 / 1 | 3 | 161s |  |
| Check/Mod/WinKernel64Recursive.cp | проверен | 0 / 2 / 0 | 0 | 6s |  |
| Check/Mod/WinLoader64.cp | заблокирован | процедура импорта `WinKernel.WkWrite` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinMMLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinMath64.cp | проверен | 0 / 1 / 0 | 1 | 10s |  |
| Check/Mod/WinNetLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinPrinting64.cp | проверен | 0 / 1 / 0 | 2 | 297s | GUI |
| Check/Mod/WinProfiler64.cp | проверен | 3 / 0 / 1 | 1 | 54s |  |
| Check/Mod/WinProfilerAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/WinRealFormat64.cp | проверен | 0 / 0 / 0 | 1 | 5s |  |
| Check/Mod/WinStartup64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinSubsystem64.cp | проверен | 0 / 0 / 0 | 3 | 14s |  |
| Check/Mod/WinV24Layout64.cp | проверен | 0 / 0 / 0 | 0 | 10s |  |
| Check/Mod/WindowsTitles.cp | проверен | 1 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod64/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Com/Mod/Aggregate.cp | проверен | 9 / 0 / 7 | 3 | 749s |  |
| Com/Mod/Connect.cp | проверен | 53 / 5 / 5 | 26 | 237s |  |
| Com/Mod/Debug.cp | проверен | 10 / 1 / 0 | 10 | 275s | GUI |
| Com/Mod/Enum.cp | проверен | 97 / 10 / 12 | 5 | 232s |  |
| Com/Mod/EnumRect.cp | проверен | 33 / 1 / 2 | 0 | 55s |  |
| Com/Mod/InterfaceGen.cp | проверен | 0 / 0 / 0 | 10 | 33s | GUI |
| Com/Mod/Koala.cp | проверен | 0 / 2 / 0 | 2 | 20s |  |
| Com/Mod/KoalaDll.cp | проверен | 0 / 3 / 0 | 2 | 19s |  |
| Com/Mod/KoalaExe.cp | проверен | 0 / 3 / 0 | 5 | 29s |  |
| Com/Mod/KoalaTst.cp | проверен | 6 / 1 / 0 | 1 | 32s |  |
| Com/Mod/Object.cp | проверен | 27 / 10 / 14 | 12 | 1081s |  |
| Com/Mod/PhoneBook.cp | проверен | 13 / 5 / 3 | 3 | 72s |  |
| Com/Mod/PhoneBookActiveX.cp | проверен | 7 / 1 / 4 | 12 | 48s |  |
| Com/Mod/PhoneBookClient.cp | проверен | 0 / 0 / 0 | 1 | 39s |  |
| Com/Mod/Tools.cp | проверен | 0 / 0 / 0 | 20 | 63s |  |
| Com/Mod/TypeLibs.cp | проверен | 9 / 1 / 0 | 29 | 1350s | GUI |
| Comm/Mod/ObxStreamsClient.cp | проверен | 34 / 2 / 7 | 1 | 6s | GUI |
| Comm/Mod/ObxStreamsServer.cp | проверен | 17 / 2 / 8 | 1 | 9s | GUI |
| Comm/Mod/Streams.cp | проверен | 0 / 4 / 2 | 0 | 52s |  |
| Comm/Mod/TCP.cp | проверен | 0 / 2 / 0 | 0 | 1s |  |
| Comm/Mod/TCP__Fbsd.cp | проверен | 91 / 15 / 22 | 7 | 17s |  |
| Comm/Mod/TCP__Lin.cp | проверен | 76 / 15 / 17 | 8 | 17s |  |
| Comm/Mod/TCP__Nbsd.cp | проверен | 91 / 15 / 22 | 7 | 17s |  |
| Comm/Mod/TCP__Obsd.cp | проверен | 91 / 15 / 22 | 7 | 18s |  |
| Comm/Mod/TCP__Win.cp | проверен | 29 / 8 / 31 | 18 | 175s |  |
| Comm/Mod/V24.cp | проверен | 0 / 10 / 0 | 5 | 1s |  |
| Comm/Mod/V24__Fbsd.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Lin.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Nbsd.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Obsd.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Win.cp | проверен | 74 / 28 / 36 | 1 | 235s |  |
| Comm_dev/Mod/Fixes.cp | проверен | 19 / 0 / 13 | 0 | 18s |  |
| Comm_dev/Mod/FixesLin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Comm_dev/Mod64/Resolver.cp | проверен | 3 / 0 / 9 | 1 | 2s |  |
| Cons/Mod/Compiler.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Cons/Mod/Fonts.cp | проверен | 4 / 4 / 2 | 0 | 89s | GUI |
| Cons/Mod/Interp.cp | проверен | 1 / 2 / 6 | 4 | 15s | GUI |
| Cons/Mod/Log.cp | проверен | 19 / 2 / 9 | 2 | 19s |  |
| Cons/Mod/Windows.cp | проверен | 14 / 35 / 2 | 1 | 10s | GUI |
| Crypto/Mod/AES.cp | проверен | 221 / 1 / 302 | 6 | 57s |  |
| Crypto/Mod/ARC4.cp | проверен | 53 / 16 / 2 | 1 | 6s |  |
| Crypto/Mod/ASN1.cp | проверен | 111 / 7 / 10 | 1 | 31s |  |
| Crypto/Mod/AesNi.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/AosBIT.cp | проверен | 43 / 30 / 1 | 9 | 19s |  |
| Crypto/Mod/AosBigNumbers.cp | проверен | 72 / 17 / 78 | 57 | 83s |  |
| Crypto/Mod/AosClock.cp | проверен | 26 / 1 / 12 | 0 | 3s |  |
| Crypto/Mod/AosCommStreams.cp | проверен | 9 / 5 / 0 | 6 | 0s |  |
| Crypto/Mod/AosCompat.cp | проверен | 67 / 53 / 3 | 43 | 37s |  |
| Crypto/Mod/AosDates.cp | проверен | 209 / 30 / 125 | 6 | 41s |  |
| Crypto/Mod/AosFileStreams.cp | проверен | 56 / 17 / 12 | 9 | 12s |  |
| Crypto/Mod/AosIP.cp | проверен | 92 / 0 / 25 | 3 | 42s |  |
| Crypto/Mod/AosPipes.cp | проверен | 1 / 6 / 102 | 6 | 680s |  |
| Crypto/Mod/AosRandom.cp | проверен | 188 / 15 / 2 | 4 | 708s |  |
| Crypto/Mod/AosRealConversions.cp | проверен | 0 / 7 / 0 | 7 | 0s |  |
| Crypto/Mod/AosStreams.cp | проверен | 57 / 11 / 642 | 112 | 56s |  |
| Crypto/Mod/AosStrings.cp | проверен | 79 / 23 / 507 | 64 | 54s |  |
| Crypto/Mod/AosTCP.cp | проверен | 24 / 2 / 0 | 2 | 2s |  |
| Crypto/Mod/Arch.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Crypto/Mod/Base64.cp | проверен | 144 / 26 / 38 | 0 | 12s |  |
| Crypto/Mod/Blowfish.cp | проверен | 358 / 6 / 0 | 8 | 105s |  |
| Crypto/Mod/CAST.cp | проверен | 36 / 19 / 759 | 7 | 255s |  |
| Crypto/Mod/ChaCha20.cp | проверен | 79 / 4 / 109 | 5 | 211s |  |
| Crypto/Mod/Ciphers.cp | проверен | 72 / 11 / 17 | 2 | 12s |  |
| Crypto/Mod/Cnsa.cp | проверен | 54 / 8 / 36 | 1 | 108s |  |
| Crypto/Mod/DES.cp | проверен | 241 / 6 / 30 | 4 | 80s |  |
| Crypto/Mod/DES3.cp | проверен | 35 / 4 / 0 | 4 | 1s |  |
| Crypto/Mod/DiffieHellman.cp | проверен | 14 / 2 / 0 | 2 | 17s |  |
| Crypto/Mod/EC.cp | проверен | 65 / 6 / 177 | 19 | 98s |  |
| Crypto/Mod/ECDSA.cp | проверен | 85 / 9 / 5 | 0 | 23s |  |
| Crypto/Mod/Ed25519.cp | проверен | 79 / 6 / 3 | 4 | 71s |  |
| Crypto/Mod/FieldElement.cp | проверен | 123 / 4 / 0 | 7 | 4s |  |
| Crypto/Mod/Fortuna.cp | проверен | 100 / 36 / 39 | 7 | 101s |  |
| Crypto/Mod/FortunaRng.cp | проверен | 116 / 28 / 46 | 8 | 69s |  |
| Crypto/Mod/Gcm.cp | проверен | 68 / 8 / 68 | 19 | 309s |  |
| Crypto/Mod/HKDF.cp | проверен | 37 / 0 / 17 | 0 | 18s |  |
| Crypto/Mod/HMAC.cp | проверен | 64 / 8 / 18 | 0 | 8s |  |
| Crypto/Mod/Hashes.cp | проверен | 4 / 3 / 0 | 2 | 0s |  |
| Crypto/Mod/IDEA.cp | проверен | 28 / 4 / 138 | 6 | 198s |  |
| Crypto/Mod/KeccakF1600.cp | проверен | 167 / 4 / 7 | 7 | 47s |  |
| Crypto/Mod/KeccakSponge.cp | проверен | 102 / 20 / 35 | 0 | 42s |  |
| Crypto/Mod/LMS.cp | проверен | 117 / 21 / 364 | 16 | 71s |  |
| Crypto/Mod/MD5.cp | проверен | 41 / 4 / 64 | 3 | 114s |  |
| Crypto/Mod/MLDSA.cp | проверен | 68 / 11 / 42 | 40 | 144s |  |
| Crypto/Mod/MLKEM.cp | проверен | 0 / 0 / 38 | 32 | 290s |  |
| Crypto/Mod/ModExp.cp | проверен | 5 / 2 / 2 | 4 | 39s |  |
| Crypto/Mod/MontAsm.cp | проверен | 9 / 7 / 0 | 3 | 1s |  |
| Crypto/Mod/OcspFetch.cp | проверен | 94 / 7 / 37 | 3 | 46s |  |
| Crypto/Mod/OsRandom.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/OsRandom__Lin.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Crypto/Mod/OsRandom__Win.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/PKCS1.cp | проверен | 71 / 8 / 161 | 0 | 62s |  |
| Crypto/Mod/PKCS8.cp | проверен | 60 / 29 / 19 | 8 | 293s |  |
| Crypto/Mod/PSS.cp | проверен | 73 / 2 / 157 | 1 | 122s |  |
| Crypto/Mod/Primes.cp | проверен | 12 / 1 / 0 | 9 | 47s |  |
| Crypto/Mod/RSA.cp | проверен | 180 / 15 / 51 | 0 | 36s |  |
| Crypto/Mod/SHA1.cp | проверен | 0 / 16 / 110 | 7 | 62s |  |
| Crypto/Mod/SHA256.cp | проверен | 0 / 2 / 33 | 9 | 491s |  |
| Crypto/Mod/SHA3.cp | проверен | 5 / 3 / 1 | 4 | 1s |  |
| Crypto/Mod/SHA384.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/SHA512.cp | проверен | 86 / 1 / 14 | 7 | 61s |  |
| Crypto/Mod/SLHDSA.cp | проверен | 270 / 42 / 244 | 27 | 75s |  |
| Crypto/Mod/Sha512Sse.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/SigState.cp | проверен | 114 / 20 / 8 | 2 | 17s |  |
| Crypto/Mod/TCPServices.cp | проверен | 16 / 5 / 7 | 3 | 19s |  |
| Crypto/Mod/TLS.cp | проверен | 28 / 1 / 81 | 339 | 97s |  |
| Crypto/Mod/TLSPush.cp | проверен | 108 / 26 / 19 | 8 | 31s |  |
| Crypto/Mod/TLSStream.cp | проверен | 7 / 4 / 3 | 5 | 2s |  |
| Crypto/Mod/Utils.cp | проверен | 142 / 52 / 319 | 1 | 63s |  |
| Crypto/Mod/X25519.cp | проверен | 146 / 5 / 13 | 0 | 134s |  |
| Crypto/Mod/X509.cp | проверен | 130 / 0 / 24 | 78 | 64s |  |
| Crypto/Mod/XMSS.cp | проверен | 491 / 32 / 55 | 19 | 72s |  |
| Crypto/Mod64/Arch.cp | проверен | 0 / 1 / 0 | 2 | 0s |  |
| Crypto_dev/Mod/Arch.cp | проверен | 32 / 2 / 1 | 5 | 22s |  |
| Crypto_dev/Mod/BigNumbers.cp | проверен | 79 / 10 / 138 | 9 | 75s |  |
| Crypto_dev/Mod/ChaCha20.cp | проверен | 31 / 4 / 13 | 3 | 2s |  |
| Crypto_dev/Mod/Ciphers.cp | проверен | 150 / 2 / 41 | 0 | 14s |  |
| Crypto_dev/Mod/Cnsa.cp | проверен | 16 / 3 / 6 | 0 | 3s |  |
| Crypto_dev/Mod/DH.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/EC.cp | проверен | 101 / 4 / 61 | 1 | 12s |  |
| Crypto_dev/Mod/ECDSA.cp | проверен | 72 / 5 / 70 | 2 | 7s |  |
| Crypto_dev/Mod/Ed25519.cp | проверен | 7 / 4 / 10 | 2 | 1s |  |
| Crypto_dev/Mod/Gcm.cp | проверен | 43 / 2 / 4 | 3 | 1s |  |
| Crypto_dev/Mod/HKDF.cp | проверен | 6 / 2 / 1 | 4 | 0s |  |
| Crypto_dev/Mod/HMAC.cp | проверен | 108 / 4 / 10 | 2 | 6s |  |
| Crypto_dev/Mod/Hashes.cp | проверен | 103 / 3 / 46 | 0 | 5s |  |
| Crypto_dev/Mod/HeapHist.cp | проверен | 14 / 5 / 5 | 4 | 89s |  |
| Crypto_dev/Mod/Hosts.cp | проверен | 48 / 33 / 5 | 1 | 43s |  |
| Crypto_dev/Mod/LMS.cp | проверен | 91 / 21 / 241 | 5 | 55s |  |
| Crypto_dev/Mod/LMSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSA.cp | проверен | 13 / 5 / 4 | 23 | 30s |  |
| Crypto_dev/Mod/MLDSACerts.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSAData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLKEM.cp | проверен | 19 / 7 / 3 | 14 | 22s |  |
| Crypto_dev/Mod/MLKEMData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/O35.cp | проверен | 12 / 5 / 38 | 6 | 1230s |  |
| Crypto_dev/Mod/O35Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/Ocsp.cp | проверен | 10 / 1 / 5 | 6 | 112s |  |
| Crypto_dev/Mod/OcspAia.cp | проверен | 46 / 4 / 10 | 8 | 68s |  |
| Crypto_dev/Mod/OcspAiaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OcspData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OsRandom.cp | проверен | 26 / 2 / 3 | 0 | 20s |  |
| Crypto_dev/Mod/PKCS1.cp | проверен | 40 / 2 / 3 | 0 | 1s |  |
| Crypto_dev/Mod/PKCS8.cp | проверен | 29 / 9 / 5 | 19 | 6s |  |
| Crypto_dev/Mod/PKCS8Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/PRF.cp | проверен | 28 / 2 / 2 | 1 | 2s |  |
| Crypto_dev/Mod/PSS.cp | проверен | 35 / 3 / 17 | 2 | 1s |  |
| Crypto_dev/Mod/RSA.cp | проверен | 17 / 0 / 8 | 0 | 7s |  |
| Crypto_dev/Mod/SHA512.cp | проверен | 69 / 3 / 12 | 2 | 30s |  |
| Crypto_dev/Mod/SLHDSA.cp | проверен | 26 / 9 / 39 | 22 | 34s |  |
| Crypto_dev/Mod/SLHDSAData.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Crypto_dev/Mod/SlhCerts.cp | проверен | 120 / 11 / 170 | 2 | 25s |  |
| Crypto_dev/Mod/TLS.cp | проверен | 33 / 2 / 7 | 0 | 30s |  |
| Crypto_dev/Mod/TLS13.cp | проверен | 135 / 2 / 4 | 0 | 21s |  |
| Crypto_dev/Mod/TLS13Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TLSServer.cp | проверен | 2 / 0 / 2 | 1 | 25s |  |
| Crypto_dev/Mod/TLSWeb.cp | проверен | 35 / 4 / 9 | 3 | 54s |  |
| Crypto_dev/Mod/Timing.cp | проверен | 29 / 1 / 9 | 0 | 14s |  |
| Crypto_dev/Mod/TlsMem.cp | проверен | 8 / 3 / 16 | 5 | 52s |  |
| Crypto_dev/Mod/TlsMlDsa.cp | проверен | 6 / 2 / 7 | 11 | 152s |  |
| Crypto_dev/Mod/TlsMlDsaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TlsPush.cp | проверен | 67 / 5 / 219 | 13 | 63s |  |
| Crypto_dev/Mod/TlsResume.cp | проверен | 39 / 6 / 102 | 45 | 73s |  |
| Crypto_dev/Mod/TlsSlh.cp | проверен | 2 / 1 / 2 | 8 | 25s |  |
| Crypto_dev/Mod/X25519.cp | проверен | 65 / 3 / 5 | 0 | 22s |  |
| Crypto_dev/Mod/X509.cp | проверен | 39 / 0 / 13 | 8 | 29s |  |
| Crypto_dev/Mod/X509Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Modern.cp | проверен | 7 / 0 / 10 | 0 | 2s |  |
| Crypto_dev/Mod/X509ModernData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Slh.cp | проверен | 60 / 9 / 18 | 2 | 20s |  |
| Crypto_dev/Mod/X509SlhData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/XMSS.cp | проверен | 100 / 27 / 128 | 15 | 187s |  |
| Crypto_dev/Mod/XMSSData.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Ctl/Mod/ADODB.cp | проверен | 0 / 0 / 0 | 342 | 1340s |  |
| Ctl/Mod/Access9.cp | проверен | 0 / 0 / 0 | 3958 | 868s |  |
| Ctl/Mod/C.cp | заблокирован | field WinOleAut.EXCEPINFO.pfnDeferredFillIn has an unsupported type: unknown type 'EXCEPINFO' |  |  |  |
| Ctl/Mod/DAO36.cp | проверен | 0 / 0 / 0 | 518 | 1304s |  |
| Ctl/Mod/Excel9.cp | проверен | 0 / 0 / 0 | 7110 | 597s |  |
| Ctl/Mod/Graph9.cp | проверен | 0 / 0 / 0 | 1031 | 1008s |  |
| Ctl/Mod/MSForms.cp | проверен | 0 / 0 / 0 | 1417 | 1384s |  |
| Ctl/Mod/Office.cp | проверен | 0 / 0 / 0 | 1384 | 783s |  |
| Ctl/Mod/OfficeBinder.cp | проверен | 0 / 0 / 0 | 52 | 1346s |  |
| Ctl/Mod/Outlook9.cp | проверен | 0 / 0 / 0 | 1972 | 889s |  |
| Ctl/Mod/PowerPoint9.cp | проверен | 0 / 0 / 0 | 2525 | 393s |  |
| Ctl/Mod/StdType.cp | проверен | 0 / 0 / 0 | 6 | 356s |  |
| Ctl/Mod/T.cp | проверен | 29 / 15 / 19 | 126 | 297s |  |
| Ctl/Mod/VBIDE.cp | проверен | 0 / 0 / 0 | 234 | 1378s |  |
| Ctl/Mod/Word9.cp | проверен | 0 / 0 / 0 | 5092 | 398s |  |
| Demo/Mod64/ExternalVariable.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Demo/Mod64/FixCFloatWin.cp | проверен | 15 / 2 / 6 | 3 | 163s |  |
| Demo/Mod64/FixCFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/FixCFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/MD5.cp | проверен | 18 / 4 / 70 | 2 | 42s | GUI |
| Demo/Mod64/Parameters.cp | проверен | 12 / 1 / 2 | 0 | 2s | GUI |
| Demo/ModActive/Ants.cp | проверен | 58 / 25 / 111 | 51 | 172s | GUI |
| Demo/ModActive/Barber.cp | проверен | 141 / 7 / 6 | 0 | 3s |  |
| Demo/ModActive/Boring.cp | проверен | 23 / 1 / 7 | 0 | 2s |  |
| Demo/ModActive/Buffer.cp | проверен | 80 / 4 / 5 | 0 | 3s |  |
| Demo/ModActive/Group.cp | проверен | 24 / 5 / 7 | 0 | 1s |  |
| Demo/ModActive/ModuleMonitor.cp | проверен | 106 / 4 / 9 | 0 | 3s |  |
| Demo/ModActive/Philo.cp | проверен | 40 / 3 / 9 | 0 | 3s |  |
| Demo/ModActive/PingPong.cp | проверен | 17 / 2 / 7 | 0 | 4s |  |
| Demo/ModActive/Pipeline.cp | проверен | 52 / 4 / 14 | 0 | 11s |  |
| Demo/ModActive/ReaderWriter.cp | проверен | 58 / 7 / 13 | 0 | 4s |  |
| Demo/ModActive/SelectTimeout.cp | проверен | 25 / 0 / 3 | 0 | 0s |  |
| Demo/ModActive/Sieve.cp | проверен | 20 / 2 / 8 | 0 | 3s |  |
| Demo/ModActive/Support.cp | проверен | 0 / 0 / 3 | 0 | 0s |  |
| Demo/ModActive/WorkerPool.cp | проверен | 37 / 2 / 8 | 0 | 5s |  |
| Demo_dev/Mod/Examples.cp | проверен | 6 / 0 / 3 | 0 | 1s |  |
| Demo_dev/Mod/Gui.cp | проверен | 91 / 7 / 12 | 0 | 5s |  |
| Dev/Mod/AlienTool.cp | проверен | 5 / 1 / 1 | 2 | 5s | GUI |
| Dev/Mod/Analyzer.cp | проверен | 13 / 4 / 0 | 55 | 60s | GUI |
| Dev/Mod/BootLinker.cp | проверен | 12 / 8 / 11 | 3 | 99s |  |
| Dev/Mod/Browser.cp | проверен | 9 / 9 / 6 | 59 | 68s | GUI |
| Dev/Mod/CPB.cp | проверен | 112 / 27 / 158 | 56 | 50s |  |
| Dev/Mod/CPC486.cp | проверен | 87 / 30 / 12 | 84 | 44s |  |
| Dev/Mod/CPCamd64.cp | проверен | 175 / 47 / 220 | 90 | 89s |  |
| Dev/Mod/CPE.cp | проверен | 78 / 37 / 185 | 45 | 77s |  |
| Dev/Mod/CPH.cp | проверен | 27 / 7 / 6 | 11 | 20s |  |
| Dev/Mod/CPL486.cp | проверен | 66 / 38 / 418 | 42 | 341s |  |
| Dev/Mod/CPLamd64.cp | проверен | 41 / 31 / 60 | 51 | 135s |  |
| Dev/Mod/CPM.cp | проверен | 27 / 12 / 285 | 39 | 64s | GUI |
| Dev/Mod/CPP.cp | проверен | 34 / 10 / 22 | 29 | 73s |  |
| Dev/Mod/CPS.cp | проверен | 3 / 0 / 3 | 3 | 5s |  |
| Dev/Mod/CPT.cp | проверен | 64 / 9 / 4 | 48 | 67s |  |
| Dev/Mod/CPUnwind.cp | проверен | 28 / 9 / 3 | 0 | 8s |  |
| Dev/Mod/CPV486.cp | проверен | 8 / 8 / 1 | 51 | 50s |  |
| Dev/Mod/CPVamd64.cp | проверен | 8 / 8 / 1 | 53 | 46s |  |
| Dev/Mod/Chmod__Fbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Lin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Nbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Obsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Cmds.cp | проверен | 27 / 2 / 1 | 5 | 39s | GUI |
| Dev/Mod/Commanders.cp | проверен | 23 / 2 / 21 | 72 | 59s | GUI |
| Dev/Mod/Compiler.cp | проверен | 0 / 0 / 0 | 29 | 55s | GUI |
| Dev/Mod/Compiler64.cp | проверен | 0 / 0 / 0 | 29 | 53s | GUI |
| Dev/Mod/Debug.cp | проверен | 12 / 3 / 21 | 96 | 48s | GUI |
| Dev/Mod/Decoder386.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Dev/Mod/Dependencies.cp | проверен | 31 / 5 / 37 | 120 | 52s | GUI |
| Dev/Mod/HeapSpy.cp | проверен | 9 / 5 / 3 | 55 | 13s | GUI |
| Dev/Mod/Inspector.cp | проверен | 5 / 2 / 13 | 24 | 29s | GUI |
| Dev/Mod/Librarian.cp | проверен | 6 / 3 / 3 | 3 | 10s |  |
| Dev/Mod/LinkChk.cp | проверен | 10 / 4 / 13 | 10 | 32s | GUI |
| Dev/Mod/Linker.cp | проверен | 12 / 6 / 106 | 31 | 48s |  |
| Dev/Mod/Linker1.cp | проверен | 0 / 0 / 1 | 11 | 13s |  |
| Dev/Mod/LnkBase.cp | проверен | 29 / 18 / 112 | 18 | 51s |  |
| Dev/Mod/LnkLoad.cp | проверен | 35 / 20 / 9 | 16 | 9s |  |
| Dev/Mod/LnkLoad64.cp | проверен | 44 / 20 / 7 | 17 | 26s |  |
| Dev/Mod/LnkResources.cp | проверен | 52 / 19 / 6 | 14 | 62s |  |
| Dev/Mod/LnkWriteElf.cp | проверен | 17 / 15 / 48 | 21 | 124s |  |
| Dev/Mod/LnkWriteElf64.cp | проверен | 128 / 16 / 160 | 2 | 76s |  |
| Dev/Mod/LnkWriteElfStatic.cp | проверен | 26 / 17 / 54 | 2 | 56s |  |
| Dev/Mod/LnkWritePe.cp | проверен | 27 / 15 / 25 | 15 | 44s |  |
| Dev/Mod/Markers.cp | проверен | 42 / 9 / 13 | 67 | 44s | GUI |
| Dev/Mod/ModMap.cp | проверен | 12 / 1 / 11 | 2 | 1s |  |
| Dev/Mod/MsgSpy.cp | проверен | 2 / 2 / 0 | 345 | 51s | GUI |
| Dev/Mod/Packer.cp | проверен | 16 / 5 / 10 | 10 | 58s | GUI |
| Dev/Mod/Profiler.cp | проверен | 14 / 10 / 33 | 23 | 41s | GUI |
| Dev/Mod/Profiler__Lin.cp | проверен | 0 / 1 / 1 | 8 | 0s |  |
| Dev/Mod/Profiler__Win.cp | проверен | 0 / 0 / 3 | 0 | 57s |  |
| Dev/Mod/RBrowser.cp | проверен | 11 / 5 / 46 | 16 | 53s | GUI |
| Dev/Mod/References.cp | проверен | 6 / 3 / 17 | 6 | 85s | GUI |
| Dev/Mod/Search.cp | проверен | 8 / 2 / 7 | 9 | 150s | GUI |
| Dev/Mod/Selectors.cp | проверен | 256 / 5 / 19 | 42 | 81s | GUI |
| Dev/Mod/SubTool.cp | проверен | 1 / 0 / 6 | 4 | 10s | GUI |
| Dev/Mod64/Compiler.cp | проверен | 0 / 0 / 0 | 0 | 0s | GUI |
| Dev/Mod64/HeapSpy.cp | проверен | 9 / 5 / 3 | 56 | 13s | GUI |
| Dev/Mod64/Profiler__Win.cp | заблокирован | `SIZE` записи в константе: раскладка записей CP не моделируется — SIZE of this type is not supported in a constant expression |  |  |  |
| Dev_dev/Mod/CCallVar.cp | проверен | 6 / 17 / 0 | 0 | 0s |  |
| Dev_dev/Mod/CFloat.cp | проверен | 0 / 0 / 0 | 8 | 0s |  |
| Dev_dev/Mod/Odc.cp | проверен | 71 / 19 / 29 | 38 | 48s | GUI |
| Dev_dev/Mod/OdcStdTest.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Dev_dev/Mod/OdcTest.cp | проверен | 17 / 3 / 4 | 10 | 52s | GUI |
| Dev_dev/Mod/OpenArr.cp | проверен | 32 / 0 / 0 | 22 | 22s |  |
| Dev_dev/Mod/ProfLin.cp | проверен | 24 / 5 / 18 | 9 | 23s |  |
| Dev_dev/Mod/ProfLinBench.cp | проверен | 5 / 0 / 5 | 2 | 36s |  |
| Dev_dev/Mod/ProfMap.cp | проверен | 5 / 0 / 3 | 0 | 7s |  |
| Dev_dev/Mod/PtrInit.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Dev_dev/Mod/PushInt.cp | проверен | 0 / 1 / 1 | 4 | 1s |  |
| Dev_dev/Mod/Select.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Mod64/CFloatWin.cp | проверен | 0 / 0 / 0 | 5 | 0s |  |
| Dev_dev/Mod64/CFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Mod64/CFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Reject/TasksCtxCopy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksCtxVar.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksExclusiveCall.cp | проверен | 1 / 1 / 0 | 0 | 0s |  |
| Fbsd/Mod/Backends.cp | проверен | 29 / 12 / 84 | 17 | 101s | GUI |
| Fbsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 24s | GUI |
| Fbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 1s |  |
| Fbsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Fbsd/Mod/Dialog.cp | проверен | 32 / 2 / 17 | 21 | 51s | GUI |
| Fbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Fbsd/Mod/Files.cp | проверен | 98 / 23 / 63 | 45 | 58s |  |
| Fbsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 19s | GUI |
| Fbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 2s |  |
| Fbsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Init.cp | проверен | 0 / 1 / 4 | 3 | 46s | GUI |
| Fbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 14s |  |
| Fbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Fbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Kernel.cp | проверен | 0 / 0 / 20 | 31 | 121s |  |
| Fbsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Fbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Mechanisms.cp | проверен | 15 / 12 / 28 | 13 | 76s | GUI |
| Fbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/PackedFiles.cp | проверен | 30 / 6 / 6 | 46 | 41s |  |
| Fbsd/Mod/Ports.cp | проверен | 41 / 9 / 205 | 10 | 149s | GUI |
| Fbsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 42s | GUI |
| Fbsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 10s |  |
| Fbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fig/Mod/Basic.cp | проверен | 190 / 15 / 176 | 78 | 152s | GUI |
| Fig/Mod/Cmds.cp | проверен | 71 / 3 / 11 | 16 | 50s | GUI |
| Fig/Mod/Models.cp | проверен | 156 / 29 / 26 | 81 | 96s | GUI |
| Fig/Mod/Points.cp | проверен | 69 / 6 / 2 | 21 | 15s | GUI |
| Fig/Mod/Views.cp | проверен | 77 / 3 / 31 | 93 | 67s | GUI |
| Form/Mod/Cmds.cp | проверен | 20 / 3 / 32 | 20 | 51s | GUI |
| Form/Mod/Controllers.cp | проверен | 57 / 15 / 45 | 75 | 52s | GUI |
| Form/Mod/Gen.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Form/Mod/Models.cp | проверен | 37 / 12 / 16 | 31 | 59s | GUI |
| Form/Mod/Views.cp | проверен | 62 / 7 / 11 | 27 | 10s | GUI |
| Gl3d/Mod/Audio.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/AudioSynth.cp | проверен | 7 / 5 / 0 | 9 | 17s |  |
| Gl3d/Mod/Bench.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Gl3d/Mod/City0.cp | проверен | 0 / 0 / 32 | 20 | 243s |  |
| Gl3d/Mod/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Glf.cp | проверен | 0 / 0 / 0 | 20 | 0s |  |
| Gl3d/Mod/Glx.cp | проверен | 0 / 23 / 11 | 1 | 2s |  |
| Gl3d/Mod/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/Sdl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Test.cp | проверен | 8 / 1 / 1 | 3 | 1s |  |
| Gl3d/Mod/Win.cp | проверен | 40 / 24 / 15 | 7 | 18s |  |
| Gl3d/ModActive/City0Gui.cp | проверен | 6 / 2 / 12 | 10 | 79s |  |
| Gl3d/ModActive/Sky.cp | проверен | 5 / 0 / 2 | 5 | 0s |  |
| Gl3d/ModActive/Traffic.cp | проверен | 48 / 36 / 52 | 47 | 62s |  |
| Gl3d/ModActive/TrafficGui.cp | проверен | 0 / 0 / 0 | 38 | 36s |  |
| Gl3d/ModWin/Audio.cp | проверен | 7 / 1 / 1 | 10 | 67s |  |
| Gl3d/ModWin/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/Glf.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Gl3d/ModWin/Glx.cp | проверен | 0 / 13 / 19 | 2 | 338s |  |
| Gl3d/ModWin/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/ModWin/Sdl.cp | проверен | 0 / 0 / 0 | 1 | 10s |  |
| Gl3d/ModWin/Win.cp | проверен | 24 / 4 / 10 | 10 | 1369s |  |
| Gl3d_dev/Mod/Audio.cp | проверен | 3 / 1 / 0 | 18 | 0s |  |
| Gl3d_dev/ModActive/Traffic.cp | проверен | 7 / 0 / 20 | 6 | 48s |  |
| Gl3d_dev/ModWin/Win.cp | заблокирован | процедура импорта `Win.Scancode` отброшена в заглушке (тип параметра) |  |  |  |
| Iface/Mod/Ifaces.cp | проверен | 19 / 2 / 4 | 0 | 61s |  |
| Json/Mod/Api.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Json/Mod/Base.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Json/Mod/Bench.cp | проверен | 9 / 1 / 5 | 3 | 2s |  |
| Json/Mod/Dom.cp | проверен | 40 / 6 / 118 | 17 | 71s |  |
| Json/Mod/Examples.cp | проверен | 16 / 2 / 6 | 9 | 52s |  |
| Json/Mod/Native.cp | проверен | 30 / 17 / 11 | 13 | 24s |  |
| Json/Mod/Test.cp | проверен | 9 / 1 / 5 | 3 | 1s |  |
| Json/Mod/TestDispatch.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Json/Mod/Write.cp | проверен | 92 / 25 / 8 | 24 | 5s |  |
| Kprobe_dev/Mod/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/B.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Db.cp | проверен | 72 / 159 / 4 | 28 | 37s |  |
| Kv/ModActive/Fault.cp | проверен | 210 / 40 / 6 | 0 | 22s |  |
| Kv/ModActive/Lin.cp | проверен | 12 / 5 / 3 | 2 | 0s |  |
| Kv/ModActive/Pages.cp | проверен | 0 / 0 / 121 | 5 | 118s |  |
| Kv/ModActive/Store.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Tree.cp | проверен | 82 / 7 / 167 | 31 | 40s |  |
| Kv_dev/Mod/Basic.cp | проверен | 55 / 4 / 44 | 6 | 7s |  |
| Kv_dev/Mod/Bench.cp | проверен | 59 / 4 / 34 | 0 | 41s |  |
| Kv_dev/Mod/Crash.cp | проверен | 22 / 1 / 24 | 2 | 32s |  |
| Kv_dev/Mod/Model.cp | проверен | 79 / 20 / 24 | 3 | 263s |  |
| Kv_dev/Mod/Tasks.cp | проверен | 41 / 7 / 36 | 6 | 15s |  |
| Kv_dev/Mod/Tree.cp | проверен | 0 / 1 / 89 | 8 | 51s |  |
| Lin/Mod/Backends.cp | проверен | 44 / 20 / 55 | 14 | 97s | GUI |
| Lin/Mod/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 9 | 1s | GUI |
| Lin/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Lin/Mod/Dates.cp | проверен | 11 / 0 / 8 | 2 | 1s |  |
| Lin/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 180s | GUI |
| Lin/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Lin/Mod/Fenv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/FileDrops.cp | проверен | 2 / 1 / 0 | 2 | 0s | GUI |
| Lin/Mod/Files.cp | проверен | 99 / 24 / 65 | 45 | 59s |  |
| Lin/Mod/Files64.cp | проверен | 86 / 19 / 45 | 44 | 104s |  |
| Lin/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 15s | GUI |
| Lin/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Gtk3Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Util.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Gtk4Bootstrap.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Lin/Mod/Gtk4Files.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4IO.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Util.cp | проверен | 0 / 0 / 0 | 5 | 0s |  |
| Lin/Mod/Gtk4X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gui.cp | проверен | 30 / 4 / 7 | 3 | 3s |  |
| Lin/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Init.cp | проверен | 2 / 1 / 2 | 3 | 44s | GUI |
| Lin/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 16s |  |
| Lin/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Lin/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Kernel.cp | проверен | 0 / 0 / 20 | 34 | 120s |  |
| Lin/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 0s |  |
| Lin/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Mechanisms.cp | проверен | 42 / 14 / 142 | 12 | 77s | GUI |
| Lin/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/PackedFiles.cp | проверен | 30 / 6 / 6 | 46 | 43s |  |
| Lin/Mod/Ports.cp | проверен | 61 / 8 / 31 | 22 | 69s | GUI |
| Lin/Mod/PrintPorts.cp | проверен | 76 / 20 / 17 | 8 | 31s | GUI |
| Lin/Mod/Printers.cp | проверен | 22 / 3 / 47 | 12 | 80s | GUI |
| Lin/Mod/RastersPng.cp | проверен | 45 / 7 / 12 | 5 | 27s | GUI |
| Lin/Mod/Registry.cp | проверен | 4 / 1 / 1 | 13 | 10s |  |
| Lin/Mod/Rt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Backends.cp | проверен | 43 / 20 / 56 | 14 | 81s | GUI |
| Lin/Mod64/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Files.cp | проверен | 98 / 25 / 62 | 47 | 106s |  |
| Lin/Mod64/Files64.cp | проверен | 91 / 22 / 37 | 44 | 105s |  |
| Lin/Mod64/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk3Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk3Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk3Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk4Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk4Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk4Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Kernel.cp | проверен | 0 / 0 / 20 | 37 | 121s |  |
| Lin/Mod64/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64Active/Kernel.cp | проверен | 0 / 0 / 20 | 51 | 120s |  |
| Lin/Mod64Active/Os.cp | проверен | 18 / 0 / 13 | 22 | 2s |  |
| Lin/ModActive/Console.cp | проверен | 59 / 29 / 6 | 12 | 11s |  |
| Lin/ModActive/Init.cp | проверен | 2 / 1 / 2 | 3 | 39s | GUI |
| Lin/ModActive/Kernel.cp | проверен | 0 / 0 / 20 | 48 | 121s |  |
| Lin/ModActive/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/ModActive/Os.cp | проверен | 18 / 0 / 13 | 22 | 3s |  |
| Lin/ModActive/Pace.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/ModActive/Threads.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin_dev/Mod/Files.cp | проверен | 36 / 2 / 6 | 9 | 2s |  |
| Lin_dev/Mod/ForeignNew.cp | проверен | 11 / 0 / 0 | 3 | 1s |  |
| Lin_dev/Mod/TrapChain.cp | проверен | 0 / 12 / 0 | 1 | 2s |  |
| Lin_dev/Mod/WaylandProbe.cp | проверен | 0 / 0 / 1 | 4 | 1s | GUI |
| Mdi/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 7s |  |
| Mdi/Mod/Init.cp | проверен | 0 / 0 / 0 | 2 | 17s |  |
| Mdi/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Mdi/Mod/Menus.cp | проверен | 0 / 2 / 0 | 61 | 183s | GUI |
| Mdi/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 23s | GUI |
| Mdi/Mod64/Config.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Mdi/Mod64/Init.cp | проверен | 0 / 0 / 0 | 2 | 16s |  |
| Mdi/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 7s |  |
| Mdi/Mod64/Menus.cp | проверен | 0 / 2 / 0 | 61 | 144s | GUI |
| Mdi/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 30s | GUI |
| Nbsd/Mod/Backends.cp | проверен | 29 / 12 / 84 | 17 | 102s | GUI |
| Nbsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 22s | GUI |
| Nbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Nbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Nbsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Nbsd/Mod/Dialog.cp | проверен | 31 / 2 / 18 | 21 | 50s | GUI |
| Nbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 0s |  |
| Nbsd/Mod/Files.cp | проверен | 94 / 24 / 66 | 45 | 107s |  |
| Nbsd/Mod/Files64.cp | проверен | 85 / 19 / 26 | 44 | 59s |  |
| Nbsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 19s | GUI |
| Nbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 2s |  |
| Nbsd/Mod/Init.cp | проверен | 0 / 1 / 4 | 3 | 45s | GUI |
| Nbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 13s |  |
| Nbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Nbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Kernel.cp | проверен | 0 / 0 / 20 | 31 | 121s |  |
| Nbsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 0s |  |
| Nbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Mechanisms.cp | проверен | 15 / 12 / 28 | 13 | 78s | GUI |
| Nbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/PackedFiles.cp | проверен | 30 / 6 / 6 | 46 | 40s |  |
| Nbsd/Mod/Ports.cp | проверен | 41 / 9 / 205 | 10 | 159s | GUI |
| Nbsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 43s | GUI |
| Nbsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 9s |  |
| Nbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Backends.cp | проверен | 29 / 12 / 84 | 17 | 101s | GUI |
| Obsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 23s | GUI |
| Obsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Obsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 1s |  |
| Obsd/Mod/Dialog.cp | проверен | 32 / 2 / 17 | 21 | 52s | GUI |
| Obsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 0s |  |
| Obsd/Mod/Files.cp | проверен | 98 / 23 / 63 | 45 | 61s |  |
| Obsd/Mod/Files64.cp | проверен | 80 / 19 / 31 | 44 | 69s |  |
| Obsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 19s | GUI |
| Obsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 2s |  |
| Obsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Init.cp | проверен | 0 / 1 / 4 | 3 | 48s | GUI |
| Obsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 16s |  |
| Obsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Kernel.cp | проверен | 0 / 0 / 20 | 32 | 121s |  |
| Obsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 0s |  |
| Obsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Mechanisms.cp | проверен | 15 / 12 / 28 | 13 | 81s | GUI |
| Obsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/PackedFiles.cp | проверен | 30 / 6 / 6 | 46 | 44s |  |
| Obsd/Mod/Ports.cp | проверен | 41 / 9 / 205 | 10 | 159s | GUI |
| Obsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 44s | GUI |
| Obsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 11s |  |
| Obsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obx/Mod/Actions.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Address0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Address1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Address2.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ascii.cp | проверен | 43 / 12 / 7 | 3 | 108s | GUI |
| Obx/Mod/BlackBox.cp | проверен | 325 / 23 / 7 | 39 | 46s | GUI |
| Obx/Mod/Buttons.cp | проверен | 111 / 2 / 33 | 29 | 87s | GUI |
| Obx/Mod/Calc.cp | проверен | 98 / 28 / 65 | 39 | 112s | GUI |
| Obx/Mod/Caps.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Cas0.cp | проверен | 20 / 4 / 12 | 0 | 1s |  |
| Obx/Mod/Cas1.cp | проверен | 7 / 1 / 1 | 3 | 1s |  |
| Obx/Mod/Cas2.cp | проверен | 14 / 5 / 18 | 0 | 1s |  |
| Obx/Mod/Comparables.cp | проверен | 0 / 0 / 20 | 0 | 1s |  |
| Obx/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/ContIter.cp | проверен | 5 / 0 / 1 | 0 | 0s | GUI |
| Obx/Mod/ControlShifter.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Controls.cp | проверен | 76 / 3 / 0 | 1 | 5s | GUI |
| Obx/Mod/Conv.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Count0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Count1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ctrls.cp | проверен | 45 / 5 / 39 | 43 | 53s | GUI |
| Obx/Mod/Cubes.cp | проверен | 363 / 3 / 4 | 1 | 149s | GUI |
| Obx/Mod/Db.cp | проверен | 7 / 0 / 1 | 2 | 8s | GUI |
| Obx/Mod/Dialog.cp | проверен | 4 / 8 / 9 | 0 | 35s |  |
| Obx/Mod/Fact.cp | проверен | 13 / 1 / 14 | 1 | 10s | GUI |
| Obx/Mod/FileTree.cp | проверен | 5 / 1 / 9 | 3 | 27s | GUI |
| Obx/Mod/FldCtrls.cp | проверен | 399 / 12 / 1252 | 2 | 289s | GUI |
| Obx/Mod/Graphs.cp | проверен | 199 / 5 / 15 | 27 | 51s | GUI |
| Obx/Mod/Hello0.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Obx/Mod/Hello1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/LabelLister.cp | проверен | 4 / 0 / 3 | 0 | 3s | GUI |
| Obx/Mod/Lines.cp | проверен | 69 / 12 / 4 | 38 | 46s | GUI |
| Obx/Mod/Links.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Lookup0.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/Lookup1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/MMerge.cp | проверен | 0 / 0 / 0 | 6 | 23s | GUI |
| Obx/Mod/Omosi.cp | проверен | 80 / 30 / 65 | 52 | 48s | GUI |
| Obx/Mod/Open0.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Obx/Mod/Open1.cp | проверен | 0 / 0 / 0 | 3 | 4s | GUI |
| Obx/Mod/Orders.cp | проверен | 48 / 14 / 5 | 5 | 53s | GUI |
| Obx/Mod/PDBRep0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep2.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/PDBRep3.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/PDBRep4.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ParCmd.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Patterns.cp | проверен | 125 / 1 / 8 | 0 | 4s | GUI |
| Obx/Mod/PhoneDB.cp | проверен | 12 / 1 / 0 | 0 | 1s |  |
| Obx/Mod/PhoneUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/PhoneUI1.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Pi.cp | проверен | 2 / 0 / 6 | 0 | 2s |  |
| Obx/Mod/Points.cp | проверен | 219 / 26 / 15 | 0 | 5s |  |
| Obx/Mod/Printables.cp | проверен | 0 / 0 / 8 | 0 | 0s |  |
| Obx/Mod/Random.cp | проверен | 3 / 1 / 0 | 0 | 0s |  |
| Obx/Mod/RatCalc.cp | проверен | 15 / 2 / 31 | 13 | 56s | GUI |
| Obx/Mod/Sample.cp | проверен | 3 / 3 / 0 | 0 | 0s |  |
| Obx/Mod/Scroll.cp | проверен | 1508 / 5 / 211 | 0 | 71s | GUI |
| Obx/Mod/Stores.cp | проверен | 55 / 4 / 17 | 0 | 7s |  |
| Obx/Mod/Sun.cp | проверен | 65 / 30 / 0 | 6 | 3s |  |
| Obx/Mod/TabViews.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Obx/Mod/Tabs.cp | проверен | 3 / 2 / 6 | 1 | 3s | GUI |
| Obx/Mod/Tickers.cp | проверен | 203 / 7 / 37 | 0 | 35s | GUI |
| Obx/Mod/Trap.cp | проверен | 0 / 0 / 2 | 0 | 1s | GUI |
| Obx/Mod/Twins.cp | проверен | 861 / 62 / 56 | 0 | 150s | GUI |
| Obx/Mod/UnitConv.cp | проверен | 0 / 3 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views0.cp | проверен | 0 / 1 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views1.cp | проверен | 44 / 1 / 0 | 0 | 1s | GUI |
| Obx/Mod/Views10.cp | проверен | 284 / 4 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views11.cp | проверен | 294 / 5 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views12.cp | проверен | 321 / 8 / 1 | 0 | 9s | GUI |
| Obx/Mod/Views13.cp | проверен | 86 / 10 / 1 | 23 | 3s | GUI |
| Obx/Mod/Views14.cp | проверен | 176 / 12 / 2 | 3 | 8s | GUI |
| Obx/Mod/Views2.cp | проверен | 154 / 1 / 0 | 0 | 5s | GUI |
| Obx/Mod/Views3.cp | проверен | 176 / 1 / 0 | 0 | 6s | GUI |
| Obx/Mod/Views4.cp | проверен | 253 / 1 / 0 | 0 | 9s | GUI |
| Obx/Mod/Views5.cp | проверен | 497 / 5 / 488 | 0 | 110s | GUI |
| Obx/Mod/Views6.cp | проверен | 544 / 5 / 608 | 0 | 88s | GUI |
| Obx/Mod/Visitor.cp | проверен | 20 / 11 / 0 | 0 | 2s |  |
| Obx/Mod/Wrappers.cp | проверен | 94 / 3 / 0 | 1 | 23s | GUI |
| Obx/Mod64Active/Actor12.cp | проверен | 13 / 5 / 5 | 0 | 4s |  |
| Obx/Mod64Active/Actor13.cp | проверен | 35 / 1 / 4 | 0 | 1s |  |
| Obx/Mod64Active/Actor14.cp | проверен | 146 / 11 / 5 | 0 | 5s |  |
| Obx/Mod64Active/Actor15.cp | проверен | 54 / 9 / 46 | 27 | 30s |  |
| Obx/Mod64Active/Actor16.cp | проверен | 1010 / 363 / 1097 | 276 | 1182s |  |
| Obx/Mod64Active/Ants.cp | проверен | 0 / 0 / 63 | 67 | 500s |  |
| Obx/Mod64Active/AntsNode.cp | проверен | 12 / 12 / 34 | 24 | 54s |  |
| Obx/Mod64Active/AntsView.cp | проверен | 35 / 14 / 23 | 35 | 113s | GUI |
| Obx/Mod64Active/Bank0.cp | проверен | 8 / 0 / 7 | 0 | 1s |  |
| Obx/Mod64Active/Bank1.cp | проверен | 39 / 11 / 3 | 0 | 3s |  |
| Obx/Mod64Active/Bank2.cp | проверен | 43 / 7 / 18 | 0 | 2s |  |
| Obx/Mod64Active/Bank3.cp | проверен | 30 / 4 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Bank4.cp | проверен | 6 / 0 / 0 | 5 | 0s |  |
| Obx/Mod64Active/Bank5.cp | проверен | 54 / 2 / 15 | 0 | 10s |  |
| Obx/Mod64Active/Bank6.cp | проверен | 19 / 0 / 12 | 0 | 7s |  |
| Obx/Mod64Active/BankCtx.cp | проверен | 89 / 4 / 6 | 0 | 2s |  |
| Obx/Mod64Active/BufCtx.cp | проверен | 315 / 7 / 28 | 0 | 15s |  |
| Obx/Mod64Active/Chan0.cp | проверен | 14 / 2 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Chan1.cp | проверен | 20 / 2 / 6 | 0 | 3s |  |
| Obx/Mod64Active/Chan2.cp | проверен | 5 / 2 / 8 | 0 | 1s |  |
| Obx/Mod64Active/City.cp | проверен | 2 / 15 / 298 | 261 | 119s |  |
| Obx/Mod64Active/CityMap.cp | проверен | 1 / 6 / 344 | 3 | 57s |  |
| Obx/Mod64Active/CityView.cp | проверен | 27 / 5 / 5 | 41 | 32s | GUI |
| Obx/Mod64Active/Computon.cp | проверен | 11 / 1 / 3 | 0 | 1s |  |
| Obx/Mod64Active/DownChan.cp | проверен | 50 / 0 / 9 | 0 | 3s |  |
| Obx/Mod64Active/DownCtx.cp | проверен | 92 / 1 / 9 | 0 | 3s |  |
| Obx/Mod64Active/Event0.cp | проверен | 37 / 2 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Event1.cp | проверен | 92 / 17 / 14 | 0 | 10s |  |
| Obx/Mod64Active/Event2.cp | проверен | 44 / 5 / 12 | 0 | 5s |  |
| Obx/Mod64Active/Event3.cp | проверен | 53 / 4 / 6 | 0 | 5s |  |
| Obx/Mod64Active/Event4.cp | проверен | 29 / 1 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Event5.cp | проверен | 112 / 26 / 13 | 1 | 28s |  |
| Obx/Mod64Active/File.cp | проверен | 6 / 3 / 0 | 4 | 0s |  |
| Obx/Mod64Active/Kv0.cp | проверен | 0 / 1 / 2 | 2 | 0s |  |
| Obx/Mod64Active/Kv1.cp | проверен | 37 / 10 / 30 | 2 | 165s |  |
| Obx/Mod64Active/Kv2.cp | проверен | 0 / 0 / 3 | 4 | 0s |  |
| Obx/Mod64Active/Life.cp | проверен | 59 / 41 / 3 | 60 | 41s |  |
| Obx/Mod64Active/LifeView.cp | проверен | 130 / 0 / 11 | 4 | 106s | GUI |
| Obx/Mod64Active/Once.cp | проверен | 0 / 1 / 2 | 0 | 1s |  |
| Obx/Mod64Active/PipeCtx.cp | проверен | 54 / 2 / 13 | 0 | 5s |  |
| Obx/Mod64Active/Proto0.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Restart.cp | проверен | 8 / 1 / 5 | 1 | 3s |  |
| Obx/Mod64Active/Select0.cp | проверен | 11 / 0 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Stm0.cp | проверен | 5 / 0 / 0 | 3 | 0s |  |
| Obx/Mod64Active/Stm1.cp | проверен | 0 / 0 / 2 | 3 | 0s |  |
| Obx/Mod64Active/Stm2.cp | проверен | 4 / 0 / 2 | 4 | 0s |  |
| Obx/Mod64Active/Tasks0.cp | проверен | 3 / 1 / 1 | 0 | 1s |  |
| Obx/Mod64Active/Tasks1.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks2.cp | проверен | 120 / 7 / 6 | 0 | 3s |  |
| Obx/Mod64Active/Tasks3.cp | проверен | 15 / 0 / 3 | 0 | 0s |  |
| Obx/Mod64Active/Tasks4.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod64Active/Traffic.cp | проверен | 19 / 11 / 592 | 102 | 348s |  |
| Obx/Mod64Active/TrafficBld.cp | проверен | 20 / 14 / 0 | 1 | 12s |  |
| Obx/Mod64Active/TrafficBus.cp | проверен | 20 / 18 / 0 | 3 | 1s |  |
| Obx/Mod64Active/TrafficCity.cp | проверен | 10 / 12 / 48 | 32 | 264s |  |
| Obx/Mod64Active/TrafficDem.cp | проверен | 36 / 16 / 32 | 1 | 20s |  |
| Obx/Mod64Active/TrafficLc.cp | проверен | 16 / 17 / 0 | 1 | 11s |  |
| Obx/Mod64Active/TrafficMap.cp | проверен | 71 / 14 / 393 | 7 | 43s |  |
| Obx/Mod64Active/TrafficPed.cp | проверен | 126 / 92 / 29 | 10 | 52s |  |
| Obx/Mod64Active/TrafficView.cp | проверен | 18 / 19 / 163 | 6 | 138s | GUI |
| Obx/Mod64Active/WebApp.cp | проверен | 52 / 8 / 53 | 0 | 14s |  |
| Obx/Mod64Active/WebElm.cp | проверен | 339 / 8 / 9 | 1 | 10s |  |
| Obx/Mod64Active/WebForm.cp | проверен | 51 / 0 / 3 | 0 | 9s |  |
| Obx/Mod64Active/WebFormWin.cp | проверен | 26 / 10 / 42 | 13 | 50s | GUI |
| Obx/Mod64Active/WebMulti.cp | проверен | 109 / 6 / 5 | 1 | 28s |  |
| Obx/Mod64Active/Work0.cp | проверен | 0 / 0 / 2 | 1 | 0s |  |
| Obx_dev/Mod/Ifaces.cp | проверен | 35 / 28 / 3 | 0 | 1s |  |
| Obx_dev/Mod/IfacesUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Obx_dev/Mod/Sun.cp | проверен | 0 / 2 / 0 | 11 | 0s |  |
| Obx_dev/Mod/Visitor.cp | проверен | 27 / 14 / 1 | 0 | 1s |  |
| Obx_dev/Mod64/Ants.cp | проверен | 7 / 0 / 11 | 41 | 72s |  |
| Obx_dev/Mod64/AntsGui.cp | проверен | 3 / 0 / 1 | 7 | 2s |  |
| Obx_dev/Mod64/City.cp | проверен | 1 / 8 / 18 | 22 | 37s |  |
| Obx_dev/Mod64/CityFile.cp | проверен | 0 / 0 / 5 | 0 | 1s |  |
| Obx_dev/Mod64/CityGui.cp | проверен | 0 / 0 / 3 | 3 | 2s |  |
| Obx_dev/Mod64/CityMap.cp | проверен | 1 / 4 / 146 | 16 | 34s |  |
| Obx_dev/Mod64/CitySnap.cp | проверен | 20 / 21 / 32 | 8 | 68s |  |
| Obx_dev/Mod64/Events.cp | проверен | 9 / 0 / 0 | 0 | 0s |  |
| Obx_dev/Mod64/Life.cp | проверен | 13 / 5 / 40 | 14 | 48s |  |
| Obx_dev/Mod64/LifeFile.cp | проверен | 3 / 0 / 3 | 0 | 3s |  |
| Obx_dev/Mod64/LifeGui.cp | проверен | 0 / 0 / 1 | 2 | 0s |  |
| Obx_dev/Mod64/LifeNet.cp | проверен | 6 / 3 / 0 | 9 | 32s |  |
| Obx_dev/Mod64/LifeSnap.cp | проверен | 3 / 2 / 0 | 5 | 33s |  |
| Obx_dev/Mod64/Traffic.cp | проверен | 30 / 2 / 71 | 48 | 65s |  |
| Obx_dev/Mod64/TrafficCity.cp | проверен | 8 / 1 / 10 | 10 | 68s |  |
| Obx_dev/Mod64/TrafficCityFile.cp | проверен | 0 / 0 / 6 | 0 | 1s |  |
| Obx_dev/Mod64/TrafficGui.cp | проверен | 0 / 0 / 1 | 2 | 1s |  |
| Obx_dev/Mod64/TrafficTransit.cp | проверен | 8 / 0 / 110 | 28 | 52s |  |
| Obx_dev/Mod64/WebApp.cp | проверен | 11 / 5 / 19 | 3 | 68s |  |
| Obx_dev/Mod64/WebElm.cp | проверен | 3 / 4 / 85 | 3 | 80s |  |
| Obx_dev/Mod64/WebForm.cp | проверен | 3 / 4 / 85 | 5 | 76s |  |
| Obx_dev/Mod64/WebFormWin.cp | проверен | 23 / 1 / 24 | 0 | 17s | GUI |
| Obx_dev/Mod64/WebMulti.cp | проверен | 3 / 4 / 85 | 5 | 76s |  |
| Ole/Mod/Client.cp | проверен | 0 / 0 / 0 | 140 | 38s | GUI |
| Ole/Mod/Data.cp | проверен | 0 / 0 / 0 | 72 | 13s | GUI |
| Ole/Mod/Server.cp | проверен | 0 / 0 / 0 | 123 | 29s | GUI |
| Ole/Mod/Storage.cp | проверен | 0 / 0 / 0 | 32 | 59s | GUI |
| Ole/Mod/Views.cp | проверен | 0 / 1 / 0 | 4 | 85s | GUI |
| Ole/Mod/Windows.cp | проверен | 1 / 4 / 0 | 0 | 18s | GUI |
| Paket/Mod/Controller.cp | проверен | 2 / 0 / 3 | 2 | 2s | GUI |
| Paket/Mod/Decode.cp | проверен | 2 / 0 / 1 | 2 | 15s | GUI |
| Paket/Mod/Feed.cp | проверен | 4 / 0 / 2 | 0 | 1s |  |
| Paket/Mod/Files.cp | проверен | 6 / 1 / 4 | 3 | 10s | GUI |
| Paket/Mod/Http.cp | проверен | 117 / 8 / 5 | 7 | 143s | GUI |
| Paket/Mod/Model.cp | проверен | 9 / 5 / 2 | 1 | 2s |  |
| Paket/Mod/Reader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Paket/Mod/View.cp | проверен | 0 / 0 / 0 | 4 | 28s | GUI |
| Raft/ModActive/Core.cp | проверен | 177 / 51 / 79 | 34 | 41s |  |
| Raft/ModActive/KvStorage.cp | проверен | 53 / 21 / 89 | 3 | 42s |  |
| Raft/ModActive/Sm.cp | проверен | 32 / 14 / 4 | 5 | 2s |  |
| Raft/ModActive/Storage.cp | проверен | 67 / 11 / 3 | 0 | 4s |  |
| Raft/ModActive/VLog.cp | проверен | 0 / 0 / 24 | 18 | 241s |  |
| Raft/ModActive/VMembers.cp | проверен | 0 / 0 / 24 | 48 | 244s |  |
| Raft/ModActive/VNode.cp | проверен | 207 / 34 / 83 | 33 | 64s |  |
| Raft/ModActive/VNodeTcp.cp | проверен | 143 / 22 / 62 | 43 | 52s |  |
| Raft/ModActive/VStore.cp | проверен | 539 / 17 / 15 | 1 | 58s |  |
| Raft_dev/Mod/Bench.cp | проверен | 21 / 5 / 6 | 7 | 33s |  |
| Raft_dev/Mod/Sim.cp | проверен | 108 / 25 / 18 | 122 | 35s |  |
| Raft_dev/Mod/VMembers.cp | проверен | 26 / 2 / 63 | 15 | 58s |  |
| Raft_dev/Mod/VNet.cp | проверен | 16 / 12 / 1 | 12 | 22s |  |
| Raft_dev/Mod/VNode.cp | проверен | 452 / 15 / 0 | 25 | 65s |  |
| Raft_dev/Mod/VNodeTcp.cp | проверен | 58 / 13 / 3 | 110 | 54s |  |
| Raft_dev/Mod/VPort.cp | проверен | 369 / 14 / 2 | 23 | 68s |  |
| Raft_dev/Mod/VSim.cp | проверен | 543 / 16 / 21 | 51 | 200s |  |
| Robust/Mod64Active/Parallel.cp | проверен | 6 / 3 / 2 | 0 | 2s |  |
| Robust_dev/Mod64/Client.cp | проверен | 38 / 4 / 5 | 0 | 3s |  |
| Robust_dev/Mod64/Parallel.cp | проверен | 10 / 0 / 10 | 0 | 2s |  |
| Sql/Mod/Browser.cp | проверен | 1 / 1 / 0 | 4 | 1s | GUI |
| Sql/Mod/Controls.cp | проверен | 45 / 9 / 326 | 165 | 72s | GUI |
| Sql/Mod/DB.cp | проверен | 74 / 27 / 77 | 120 | 81s |  |
| Sql/Mod/Drivers.cp | проверен | 32 / 6 / 5 | 0 | 60s |  |
| Sql/Mod/ObxDB.cp | проверен | 42 / 10 / 19 | 0 | 5s |  |
| Sql/Mod/ObxExt.cp | проверен | 1 / 4 / 12 | 0 | 0s |  |
| Sql/Mod/ObxGen.cp | проверен | 50 / 9 / 24 | 0 | 58s | GUI |
| Sql/Mod/ObxInit.cp | проверен | 42 / 0 / 0 | 0 | 1s |  |
| Sql/Mod/ObxNets.cp | проверен | 66 / 3 / 32 | 0 | 73s |  |
| Sql/Mod/ObxTab.cp | проверен | 15 / 0 / 3 | 2 | 4s | GUI |
| Sql/Mod/ObxUI.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Sql/Mod/ObxViews.cp | проверен | 8 / 7 / 9 | 45 | 51s | GUI |
| Std/Mod/Api.cp | проверен | 10 / 2 / 7 | 10 | 40s | GUI |
| Std/Mod/CFrames.cp | проверен | 19 / 8 / 0 | 0 | 2s | GUI |
| Std/Mod/Clocks.cp | проверен | 63 / 3 / 41 | 2 | 46s | GUI |
| Std/Mod/Cmds.cp | проверен | 31 / 4 / 8 | 114 | 67s | GUI |
| Std/Mod/Coder.cp | проверен | 14 / 2 / 8 | 39 | 52s | GUI |
| Std/Mod/ColorDialog.cp | проверен | 45 / 19 / 0 | 25 | 41s | GUI |
| Std/Mod/Config.cp | проверен | 5 / 0 / 3 | 2 | 12s | GUI |
| Std/Mod/Debug.cp | проверен | 14 / 3 / 15 | 19 | 49s | GUI |
| Std/Mod/Dialog.cp | проверен | 41 / 13 / 172 | 7 | 74s | GUI |
| Std/Mod/Documents.cp | проверен | 78 / 15 / 276 | 239 | 86s | GUI |
| Std/Mod/FilesBrowser.cp | проверен | 93 / 17 / 169 | 142 | 82s | GUI |
| Std/Mod/Folds.cp | проверен | 11 / 6 / 17 | 88 | 58s | GUI |
| Std/Mod/Grids.cp | проверен | 11 / 10 / 483 | 268 | 264s | GUI |
| Std/Mod/Headers.cp | проверен | 178 / 10 / 65 | 23 | 151s | GUI |
| Std/Mod/Inflate.cp | проверен | 256 / 14 / 12 | 15 | 14s |  |
| Std/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Std/Mod/Links.cp | проверен | 14 / 3 / 76 | 131 | 75s | GUI |
| Std/Mod/Loader.cp | проверен | 51 / 6 / 18 | 14 | 35s |  |
| Std/Mod/Log.cp | проверен | 2 / 2 / 22 | 28 | 48s | GUI |
| Std/Mod/MenuTool.cp | проверен | 7 / 2 / 7 | 9 | 31s | GUI |
| Std/Mod/Menus.cp | проверен | 4 / 7 / 56 | 174 | 76s | GUI |
| Std/Mod/Pictures.cp | проверен | 295 / 8 / 2 | 5 | 29s | GUI |
| Std/Mod/Rasters.cp | проверен | 187 / 36 / 21 | 17 | 521s | GUI |
| Std/Mod/RastersPng.cp | проверен | 98 / 15 / 8 | 5 | 79s | GUI |
| Std/Mod/Registry.cp | проверен | 8 / 0 / 0 | 0 | 1s |  |
| Std/Mod/Scrollbars.cp | проверен | 148 / 51 / 186 | 49 | 58s | GUI |
| Std/Mod/Scrollers.cp | проверен | 188 / 17 / 436 | 91 | 165s | GUI |
| Std/Mod/Stamps.cp | проверен | 14 / 8 / 37 | 65 | 48s | GUI |
| Std/Mod/StdCFrames.cp | проверен | 86 / 8 / 148 | 34089 | 238s | GUI |
| Std/Mod/TabFrames.cp | проверен | 68 / 4 / 223 | 86 | 77s | GUI |
| Std/Mod/TabViews.cp | проверен | 91 / 8 / 2 | 87 | 63s | GUI |
| Std/Mod/Tables.cp | проверен | 80 / 19 / 216 | 94 | 98s | GUI |
| Std/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 11 | 6s | GUI |
| Std/Mod/Tiles.cp | проверен | 3 / 3 / 3 | 130 | 98s | GUI |
| Std/Mod/ViewSizer.cp | проверен | 1 / 5 / 2 | 6 | 3s | GUI |
| Std/Mod/Windows.cp | проверен | 19 / 4 / 20 | 431 | 56s | GUI |
| Std/Mod64/Loader.cp | проверен | 51 / 6 / 18 | 14 | 40s |  |
| System/Mod/Console.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| System/Mod/Containers.cp | проверен | 284 / 4 / 6 | 107 | 116s | GUI |
| System/Mod/Controllers.cp | проверен | 27 / 1 / 11 | 67 | 27s | GUI |
| System/Mod/Controls.cp | проверен | 15 / 4 / 12 | 104223 | 57s | GUI |
| System/Mod/Converters.cp | проверен | 17 / 1 / 5 | 1 | 111s |  |
| System/Mod/Dates.cp | проверен | 42 / 27 / 0 | 0 | 415s |  |
| System/Mod/Dialog.cp | проверен | 4 / 0 / 0 | 157 | 44s | GUI |
| System/Mod/Documents.cp | проверен | 104 / 20 / 888 | 135 | 133s | GUI |
| System/Mod/Files.cp | проверен | 4 / 1 / 0 | 0 | 0s |  |
| System/Mod/Files64.cp | проверен | 4 / 1 / 0 | 0 | 1s |  |
| System/Mod/Fonts.cp | проверен | 6 / 1 / 0 | 0 | 0s |  |
| System/Mod/In.cp | проверен | 2 / 1 / 0 | 3 | 0s | GUI |
| System/Mod/Int64.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| System/Mod/Integers.cp | проверен | 40 / 37 / 3 | 37 | 85s |  |
| System/Mod/Kernel.cp | проверен | 0 / 0 / 38 | 147 | 123s |  |
| System/Mod/Librarian.cp | проверен | 5 / 5 / 2 | 2 | 3s |  |
| System/Mod/Log.cp | проверен | 18 / 0 / 0 | 1 | 0s |  |
| System/Mod/Loop.cp | проверен | 2 / 1 / 8 | 0 | 25s |  |
| System/Mod/Math.cp | проверен | 13 / 0 / 1 | 9 | 0s |  |
| System/Mod/Mechanisms.cp | проверен | 0 / 5 / 0 | 3 | 1s | GUI |
| System/Mod/Meta.cp | проверен | 30 / 13 / 23 | 136 | 22s |  |
| System/Mod/Models.cp | проверен | 78 / 0 / 32 | 2 | 6s | GUI |
| System/Mod/Ports.cp | проверен | 153 / 94 / 31 | 1 | 4s | GUI |
| System/Mod/Printers.cp | проверен | 13 / 0 / 0 | 0 | 1s | GUI |
| System/Mod/Printing.cp | проверен | 17 / 3 / 13 | 6 | 16s | GUI |
| System/Mod/Properties.cp | проверен | 49 / 9 / 1 | 6 | 9s | GUI |
| System/Mod/SMath.cp | проверен | 13 / 0 / 1 | 7 | 0s |  |
| System/Mod/Sequencers.cp | проверен | 11 / 1 / 3 | 0 | 6s |  |
| System/Mod/Services.cp | проверен | 538 / 6 / 1926 | 58 | 272s |  |
| System/Mod/Stores.cp | проверен | 77 / 9 / 88 | 70 | 51s |  |
| System/Mod/Stores64.cp | проверен | 20 / 30 / 12 | 31 | 6s |  |
| System/Mod/Strings.cp | проверен | 103 / 8 / 123 | 24 | 93s |  |
| System/Mod/Utf.cp | проверен | 35 / 1 / 1 | 1 | 1s |  |
| System/Mod/Views.cp | проверен | 11 / 5 / 6 | 158 | 25s | GUI |
| System/Mod/Windows.cp | проверен | 2 / 2 / 389 | 258 | 106s | GUI |
| System/Mod64/Int64.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| System/Mod64/Kernel.cp | проверен | 0 / 0 / 0 | 157 | 124s |  |
| System/Mod64/Kernel64.cp | проверен | 0 / 1 / 0 | 5 | 4s |  |
| System/Mod64/Math.cp | проверен | 15 / 1 / 1 | 9 | 0s |  |
| System/Mod64/Stores64.cp | проверен | 20 / 30 / 12 | 31 | 7s |  |
| System/Mod64Active/Kernel.cp | проверен | 0 / 0 / 0 | 211 | 127s |  |
| System/Mod64Active/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Kernel.cp | проверен | 0 / 0 / 38 | 200 | 123s |  |
| System/ModActive/Os.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Poller.cp | проверен | 2 / 0 / 0 | 2 | 0s |  |
| System/ModActive/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Tasks.cp | проверен | 43 / 24 / 9 | 124 | 37s | GUI |
| System_dev/Mod/ActionTrap.cp | проверен | 3 / 3 / 6 | 0 | 0s |  |
| System_dev/Mod/Basic.cp | проверен | 29 / 1 / 0 | 0 | 3s |  |
| System_dev/Mod/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod/Clock.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/Co.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/CoTests.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/GcBench.cp | проверен | 59 / 4 / 47 | 0 | 75s |  |
| System_dev/Mod/GcMany.cp | проверен | 24 / 4 / 9 | 9 | 5s |  |
| System_dev/Mod/GcStack.cp | проверен | 4 / 0 / 3 | 1 | 0s |  |
| System_dev/Mod/GcStacks.cp | проверен | 33 / 1 / 14 | 0 | 4s |  |
| System_dev/Mod/Heap.cp | проверен | 14 / 1 / 2 | 1 | 1s |  |
| System_dev/Mod/Hooks.cp | проверен | 13 / 1 / 4 | 5 | 10s |  |
| System_dev/Mod/InHeap.cp | проверен | 71 / 11 / 13 | 0 | 7s |  |
| System_dev/Mod/Int64.cp | проверен | 0 / 2 / 0 | 5 | 0s |  |
| System_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Perf.cp | проверен | 6 / 1 / 6 | 0 | 2s |  |
| System_dev/Mod/PinCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinFree.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Pins.cp | проверен | 72 / 0 / 33 | 0 | 39s |  |
| System_dev/Mod/Pump.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| System_dev/Mod/Regs.cp | проверен | 12 / 1 / 0 | 0 | 0s |  |
| System_dev/Mod/Support.cp | проверен | 11 / 4 / 0 | 0 | 1s |  |
| System_dev/Mod/Tasks.cp | проверен | 130 / 17 / 278 | 3 | 116s |  |
| System_dev/Mod/ThreadBench.cp | проверен | 14 / 1 / 9 | 9 | 14s |  |
| System_dev/Mod/ThreadHeap.cp | проверен | 101 / 19 / 34 | 9 | 52s |  |
| System_dev/Mod/Tomb.cp | проверен | 2 / 0 / 3 | 5 | 1s |  |
| System_dev/Mod/TombCode.cp | проверен | 1 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/TombHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Trap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/TrapStack.cp | проверен | 0 / 2 / 1 | 3 | 0s |  |
| System_dev/Mod/TryTrap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/UnloadGuard.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/UnloadGuardCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/WorkerThread.cp | проверен | 9 / 7 / 10 | 6 | 5s |  |
| System_dev/Mod64/Bench.cp | проверен | 192 / 19 / 71 | 0 | 36s |  |
| System_dev/Mod64/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod64/Clock.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| System_dev/Mod64/Co.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| System_dev/Mod64/SchedTrap.cp | проверен | 24 / 6 / 3 | 1 | 3s |  |
| System_dev/Mod64/StackDirs.cp | проверен | 83 / 5 / 43 | 3 | 70s |  |
| System_dev/Mod64/TasksObj.cp | проверен | 496 / 25 / 701 | 133 | 104s |  |
| System_dev/Mod64/TasksSim.cp | проверен | 78 / 7 / 93 | 70 | 52s | GUI |
| System_dev/Mod64/Unload.cp | проверен | 8 / 2 / 6 | 4 | 36s | GUI |
| System_dev/Mod64/UnloadCode.cp | проверен | 11 / 2 / 0 | 0 | 0s |  |
| System_dev/Mod64Active/ThreadRegBench.cp | проверен | 11 / 0 / 2 | 0 | 3s |  |
| System_dev/Mod64Active/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod64Active/WinTasks.cp | проверен | 94 / 9 / 19 | 0 | 9s |  |
| System_dev/Mod64Active/WinThreadHeap.cp | проверен | 86 / 16 / 15 | 7 | 10s |  |
| System_dev/ModActive/Os.cp | проверен | 17 / 14 / 23 | 8 | 11s |  |
| System_dev/ModActive/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/ModWin/WinPace.cp | проверен | 0 / 0 / 28 | 0 | 854s |  |
| Text/Mod/Cmds.cp | проверен | 14 / 8 / 19 | 65 | 63s | GUI |
| Text/Mod/Controllers.cp | проверен | 38 / 24 / 258 | 105 | 164s | GUI |
| Text/Mod/Mappers.cp | проверен | 54 / 8 / 68 | 34 | 45s | GUI |
| Text/Mod/Models.cp | проверен | 183 / 51 / 7 | 79 | 83s | GUI |
| Text/Mod/Rulers.cp | проверен | 128 / 37 / 208 | 116 | 102s | GUI |
| Text/Mod/Setters.cp | проверен | 138 / 32 / 3 | 24 | 18s | GUI |
| Text/Mod/Views.cp | проверен | 50 / 11 / 60 | 115 | 80s | GUI |
| Unit/Mod/Assert.cp | проверен | 188 / 13 / 93 | 1 | 26s |  |
| Unit/Mod/Runner.cp | проверен | 18 / 12 / 98 | 13 | 53s | GUI |
| Unit_dev/Mod/BadSetup.cp | проверен | 0 / 3 / 0 | 0 | 1s |  |
| Unit_dev/Mod/Cyr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Example.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Main.cp | проверен | 5 / 1 / 0 | 2 | 0s | GUI |
| Unit_dev/Mod/Probe.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Web/Mod/Deflate.cp | проверен | 77 / 22 / 47 | 37 | 85s |  |
| Web/Mod/Hpack.cp | проверен | 0 / 2 / 37 | 45 | 36s |  |
| Web/Mod/Http.cp | проверен | 22 / 10 / 9 | 23 | 40s |  |
| Web/Mod/Json.cp | проверен | 59 / 18 / 4 | 4 | 46s |  |
| Web/Mod/Multipart.cp | проверен | 39 / 10 / 41 | 4 | 48s |  |
| Web/Mod/Ws.cp | проверен | 56 / 39 / 42 | 4 | 113s |  |
| Web/Mod/WsDeflate.cp | проверен | 46 / 10 / 10 | 9 | 19s |  |
| Web/ModActive/Chain.cp | проверен | 148 / 28 / 12 | 25 | 55s |  |
| Web/ModActive/Client.cp | проверен | 74 / 14 / 106 | 14 | 56s |  |
| Web/ModActive/Elm.cp | проверен | 43 / 12 / 322 | 46 | 72s |  |
| Web/ModActive/Form.cp | проверен | 274 / 94 / 37 | 179 | 59s |  |
| Web/ModActive/H2.cp | проверен | 213 / 33 / 21 | 68 | 61s |  |
| Web/ModActive/H2Client.cp | проверен | 15 / 8 / 1 | 41 | 46s |  |
| Web/ModActive/H3.cp | проверен | 100 / 27 / 10 | 58 | 67s |  |
| Web/ModActive/H3Transport.cp | проверен | 127 / 50 / 221 | 31 | 67s |  |
| Web/ModActive/Qpack.cp | проверен | 128 / 3 / 300 | 28 | 51s |  |
| Web/ModActive/Quic.cp | проверен | 73 / 5 / 6 | 111 | 39s |  |
| Web/ModActive/QuicCrypto.cp | проверен | 0 / 0 / 255 | 9 | 130s |  |
| Web/ModActive/QuicServer.cp | проверен | 36 / 6 / 3 | 6 | 7s |  |
| Web/ModActive/QuicWire.cp | проверен | 102 / 54 / 9 | 4 | 23s |  |
| Web/ModActive/Reload.cp | проверен | 10 / 0 / 13 | 3 | 67s |  |
| Web/ModActive/Reply.cp | проверен | 208 / 44 / 298 | 36 | 58s |  |
| Web/ModActive/Server.cp | проверен | 201 / 24 / 167 | 113 | 57s |  |
| Web/ModActive/Sse.cp | проверен | 74 / 23 / 210 | 0 | 102s |  |
| Web/ModActive/Static.cp | проверен | 91 / 12 / 32 | 2 | 64s |  |
| Web/ModActive/Tls.cp | проверен | 14 / 8 / 6 | 10 | 46s |  |
| Web/ModActive/Transport.cp | проверен | 137 / 33 / 21 | 3 | 40s |  |
| Web/ModActive/TransportH2.cp | проверен | 65 / 13 / 4 | 33 | 40s |  |
| Web/ModActive/Upload.cp | проверен | 54 / 10 / 26 | 0 | 10s |  |
| Web/ModActive/WsActor.cp | проверен | 121 / 37 / 28 | 0 | 53s |  |
| Web/ModActive/WsClient.cp | проверен | 0 / 0 / 1 | 15 | 43s |  |
| Web/ModActive/WsServer.cp | проверен | 190 / 21 / 42 | 9 | 48s |  |
| Web_dev/Mod/Bench.cp | проверен | 2 / 3 / 1 | 3 | 1s |  |
| Web_dev/Mod/BenchChain.cp | проверен | 13 / 7 / 2 | 1 | 3s |  |
| Web_dev/Mod/Chain.cp | проверен | 32 / 11 / 510 | 25 | 84s |  |
| Web_dev/Mod/Client.cp | проверен | 29 / 4 / 102 | 2 | 103s |  |
| Web_dev/Mod/Compress.cp | проверен | 56 / 6 / 42 | 28 | 66s |  |
| Web_dev/Mod/CompressServe.cp | проверен | 56 / 3 / 31 | 4 | 74s |  |
| Web_dev/Mod/Deflate.cp | проверен | 89 / 7 / 136 | 12 | 66s |  |
| Web_dev/Mod/DeflateData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/Early.cp | проверен | 12 / 5 / 12 | 6 | 56s |  |
| Web_dev/Mod/Elm.cp | проверен | 117 / 4 / 5 | 53 | 55s |  |
| Web_dev/Mod/Form.cp | проверен | 94 / 5 / 50 | 15 | 86s |  |
| Web_dev/Mod/H2.cp | проверен | 35 / 19 / 15 | 26 | 54s |  |
| Web_dev/Mod/H2Cli.cp | проверен | 60 / 9 / 104 | 9 | 83s |  |
| Web_dev/Mod/H2Client.cp | проверен | 73 / 16 / 69 | 26 | 95s |  |
| Web_dev/Mod/H2Compress.cp | проверен | 21 / 8 / 79 | 2 | 94s |  |
| Web_dev/Mod/H2Serve.cp | проверен | 14 / 14 / 7 | 8 | 58s |  |
| Web_dev/Mod/H2Tail.cp | проверен | 55 / 13 / 130 | 56 | 78s |  |
| Web_dev/Mod/H2Tls.cp | проверен | 32 / 8 / 154 | 11 | 58s |  |
| Web_dev/Mod/H2Up.cp | проверен | 83 / 39 / 31 | 29 | 62s |  |
| Web_dev/Mod/H3.cp | проверен | 37 / 8 / 161 | 24 | 57s |  |
| Web_dev/Mod/H3Serve.cp | проверен | 62 / 15 / 174 | 0 | 62s |  |
| Web_dev/Mod/H3Transport.cp | проверен | 32 / 6 / 197 | 46 | 66s |  |
| Web_dev/Mod/Hpack.cp | проверен | 78 / 2 / 5 | 10 | 156s |  |
| Web_dev/Mod/Http.cp | проверен | 40 / 4 / 44 | 14 | 62s |  |
| Web_dev/Mod/Json.cp | проверен | 164 / 47 / 62 | 2 | 71s |  |
| Web_dev/Mod/JsonPkg.cp | проверен | 54 / 1 / 18 | 3 | 3s |  |
| Web_dev/Mod/Multipart.cp | проверен | 75 / 21 / 53 | 16 | 71s |  |
| Web_dev/Mod/Qpack.cp | проверен | 171 / 4 / 89 | 1 | 77s |  |
| Web_dev/Mod/Quic.cp | проверен | 38 / 11 / 178 | 61 | 55s |  |
| Web_dev/Mod/QuicCrypto.cp | проверен | 163 / 11 / 11 | 6 | 69s |  |
| Web_dev/Mod/QuicData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/QuicServer.cp | проверен | 42 / 6 / 127 | 6 | 56s |  |
| Web_dev/Mod/QuicWire.cp | проверен | 5 / 2 / 10 | 1 | 3s |  |
| Web_dev/Mod/Reload.cp | проверен | 13 / 2 / 9 | 38 | 80s |  |
| Web_dev/Mod/ReloadApp.cp | проверен | 11 / 3 / 2 | 0 | 2s |  |
| Web_dev/Mod/ReloadAppB.cp | проверен | 11 / 3 / 2 | 0 | 2s |  |
| Web_dev/Mod/ReloadBox.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadChain.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadHalf.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadMulti.cp | проверен | 20 / 2 / 0 | 0 | 2s |  |
| Web_dev/Mod/ReloadMultiB.cp | проверен | 20 / 2 / 0 | 0 | 3s |  |
| Web_dev/Mod/ReloadNoClose.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Web_dev/Mod/ReloadRb.cp | проверен | 10 / 3 / 1 | 0 | 1s |  |
| Web_dev/Mod/ReloadRbB.cp | проверен | 10 / 3 / 1 | 0 | 1s |  |
| Web_dev/Mod/ReloadSrc.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadWsl.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Web_dev/Mod/Reply.cp | проверен | 43 / 6 / 29 | 9 | 80s |  |
| Web_dev/Mod/Server.cp | проверен | 29 / 20 / 21 | 33 | 61s |  |
| Web_dev/Mod/Sse.cp | проверен | 17 / 8 / 18 | 7 | 62s |  |
| Web_dev/Mod/Transport.cp | проверен | 38 / 0 / 12 | 5 | 35s |  |
| Web_dev/Mod/TransportH2.cp | проверен | 24 / 14 / 24 | 44 | 71s |  |
| Web_dev/Mod/Upload.cp | проверен | 45 / 27 / 44 | 30 | 70s |  |
| Web_dev/Mod/Ws.cp | проверен | 14 / 0 / 4 | 0 | 2s |  |
| Web_dev/Mod/WsActor.cp | проверен | 137 / 8 / 18 | 24 | 88s |  |
| Web_dev/Mod/WsClient.cp | проверен | 9 / 4 / 22 | 17 | 61s |  |
| Web_dev/Mod/WsDeflate.cp | проверен | 53 / 13 / 102 | 43 | 59s |  |
| Web_dev/Mod/WsDeflateCli.cp | проверен | 0 / 0 / 1 | 3 | 19s |  |
| Web_dev/Mod/WsEcho.cp | проверен | 0 / 4 / 0 | 3 | 1s |  |
| Web_dev/Mod/WsServer.cp | проверен | 12 / 13 / 48 | 13 | 88s |  |
| Web_dev/Mod/WsTls.cp | проверен | 29 / 7 / 129 | 6 | 79s |  |
| Web_dev/Mod/WtServe.cp | проверен | 74 / 15 / 172 | 0 | 58s |  |
| Web_dev/Mod64/Scale.cp | проверен | 32 / 5 / 23 | 4 | 63s |  |
| Win/Mod/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Backends.cp | проверен | 14 / 2 / 20 | 26 | 379s | GUI |
| Win/Mod/Bitmaps.cp | проверен | 23 / 3 / 4 | 28 | 261s | GUI |
| Win/Mod/CFrames.cp | проверен | 6 / 7 / 44 | 215 | 323s | GUI |
| Win/Mod/Clipboard.cp | проверен | 0 / 4 / 0 | 3 | 82s | GUI |
| Win/Mod/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 16s | GUI |
| Win/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 5s |  |
| Win/Mod/Console.cp | проверен | 0 / 0 / 0 | 5 | 20s |  |
| Win/Mod/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Dates.cp | проверен | 0 / 0 / 2 | 2 | 35s |  |
| Win/Mod/Dialog.cp | проверен | 6 / 3 / 0 | 35 | 94s | GUI |
| Win/Mod/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Env.cp | проверен | 11 / 5 / 2 | 2 | 24s |  |
| Win/Mod/Files.cp | проверен | 50 / 12 / 15 | 61 | 180s |  |
| Win/Mod/Files64.cp | проверен | 50 / 12 / 15 | 56 | 186s |  |
| Win/Mod/Fonts.cp | проверен | 6 / 2 / 37 | 28 | 168s | GUI |
| Win/Mod/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gui.cp | проверен | 0 / 0 / 0 | 2 | 29s |  |
| Win/Mod/Init.cp | проверен | 0 / 0 / 0 | 4 | 502s | GUI |
| Win/Mod/IntDialog.cp | проверен | 0 / 0 / 0 | 9 | 202s |  |
| Win/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Win/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/Kernel.cp | проверен | 0 / 0 / 0 | 32 | 172s |  |
| Win/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Mechanisms.cp | проверен | 1 / 2 / 1 | 28 | 158s | GUI |
| Win/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/PackedFiles.cp | проверен | 30 / 4 / 2 | 48 | 209s |  |
| Win/Mod/Pictures.cp | проверен | 8 / 5 / 1 | 28 | 406s | GUI |
| Win/Mod/Ports.cp | проверен | 24 / 0 / 80 | 31 | 895s | GUI |
| Win/Mod/Printers.cp | проверен | 6 / 0 / 43 | 13 | 640s | GUI |
| Win/Mod/Rasters.cp | проверен | 28 / 5 / 5 | 4 | 60s | GUI |
| Win/Mod/Registry.cp | проверен | 0 / 0 / 0 | 12 | 43s |  |
| Win/Mod/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 30s | GUI |
| Win/Mod/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/SqlOdbc.cp | проверен | 5 / 0 / 0 | 23 | 77s |  |
| Win/Mod/SqlOdbc3.cp | проверен | 5 / 0 / 0 | 23 | 63s |  |
| Win/Mod/TabFrames.cp | проверен | 7 / 7 / 23 | 23 | 257s | GUI |
| Win/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 13 | 243s | GUI |
| Win/Mod/Windows.cp | проверен | 8 / 4 / 1 | 89 | 178s | GUI |
| Win/Mod64/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Backends.cp | проверен | 16 / 2 / 24 | 25 | 244s | GUI |
| Win/Mod64/Bitmaps.cp | проверен | 23 / 3 / 4 | 28 | 276s | GUI |
| Win/Mod64/CFrames.cp | проверен | 6 / 7 / 48 | 215 | 349s | GUI |
| Win/Mod64/Clipboard.cp | проверен | 0 / 0 / 0 | 27 | 141s | GUI |
| Win/Mod64/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 16s | GUI |
| Win/Mod64/Config.cp | проверен | 0 / 0 / 0 | 0 | 8s |  |
| Win/Mod64/Console.cp | проверен | 0 / 0 / 0 | 5 | 16s |  |
| Win/Mod64/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Dates.cp | проверен | 0 / 0 / 2 | 2 | 30s |  |
| Win/Mod64/Dialog.cp | проверен | 2 / 0 / 0 | 20 | 218s | GUI |
| Win/Mod64/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Env.cp | проверен | 14 / 5 / 2 | 1 | 37s |  |
| Win/Mod64/Files.cp | проверен | 31 / 8 / 10 | 42 | 176s |  |
| Win/Mod64/Files64.cp | проверен | 18 / 6 / 6 | 45 | 125s |  |
| Win/Mod64/Fonts.cp | проверен | 6 / 2 / 37 | 28 | 132s | GUI |
| Win/Mod64/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gui.cp | проверен | 0 / 0 / 0 | 1 | 14s |  |
| Win/Mod64/Init.cp | проверен | 0 / 0 / 1 | 4 | 852s | GUI |
| Win/Mod64/Kernel.cp | проверен | 0 / 0 / 2 | 48 | 125s |  |
| Win/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 7s |  |
| Win/Mod64/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Mechanisms.cp | проверен | 1 / 2 / 1 | 56 | 130s | GUI |
| Win/Mod64/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ntdll.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Pace.cp | проверен | 1 / 1 / 0 | 3 | 30s |  |
| Win/Mod64/PackedFiles.cp | проверен | 30 / 4 / 2 | 48 | 182s |  |
| Win/Mod64/Pictures.cp | проверен | 16 / 6 / 16 | 25 | 385s | GUI |
| Win/Mod64/Ports.cp | проверен | 29 / 0 / 79 | 28 | 1087s | GUI |
| Win/Mod64/Printers.cp | проверен | 6 / 0 / 44 | 13 | 738s | GUI |
| Win/Mod64/Rasters.cp | проверен | 28 / 5 / 5 | 4 | 65s | GUI |
| Win/Mod64/Registry.cp | проверен | 0 / 0 / 0 | 12 | 36s |  |
| Win/Mod64/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 11s | GUI |
| Win/Mod64/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/SqlOdbc.cp | проверен | 5 / 0 / 0 | 23 | 91s |  |
| Win/Mod64/SqlOdbc3.cp | проверен | 5 / 0 / 0 | 23 | 72s |  |
| Win/Mod64/TabFrames.cp | проверен | 7 / 7 / 23 | 23 | 224s | GUI |
| Win/Mod64/TextConv.cp | проверен | 13 / 33 / 0 | 11 | 260s | GUI |
| Win/Mod64/Trace.cp | проверен | 41 / 1 / 7 | 1 | 50s |  |
| Win/Mod64/Windows.cp | проверен | 8 / 4 / 1 | 89 | 191s | GUI |
| Win/Mod64Active/AsyncWork.cp | проверен | 33 / 4 / 9 | 8 | 202s |  |
| Win/Mod64Active/BCrypt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Console.cp | проверен | 18 / 10 / 1 | 7 | 193s |  |
| Win/Mod64Active/Kernel.cp | проверен | 0 / 0 / 2 | 58 | 79s |  |
| Win/Mod64Active/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Os.cp | проверен | 0 / 4 / 71 | 40 | 338s |  |
| Win/Mod64Active/Sock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Xhtml/Mod/EntitySets.cp | проверен | 1 / 6 / 0 | 0 | 1s |  |
| Xhtml/Mod/Exporter.cp | проверен | 43 / 31 / 11 | 13 | 52s | GUI |
| Xhtml/Mod/StdFileWriters.cp | проверен | 18 / 8 / 17 | 11 | 42s |  |
| Xhtml/Mod/TextTableMarkers.cp | проверен | 58 / 1 / 11 | 0 | 3s | GUI |
| Xhtml/Mod/Writers.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
