# Покрытие active_bb модулями (диалект CP)

Сгенерировано `scripts/sweep/sweep.sh` (прогон от 2026-12-24); см. `active_bb.md`. Числа: proved / failed / unknown режима безопасности; SKIPPED — число пропущенных процедур.

| модуль | статус | безопасность: proved / failed / unknown или причина | SKIPPED | время | GUI |
|---|---|---|---|---|---|
| Actor/ModActive/Dense.cp | проверен | 83 / 21 / 37 | 22 | 13s |  |
| Actor/ModActive/FileJournal.cp | проверен | 97 / 39 / 29 | 7 | 105s |  |
| Actor/ModActive/Flow.cp | проверен | 164 / 38 / 56 | 0 | 14s |  |
| Actor/ModActive/Journal.cp | проверен | 109 / 10 / 55 | 1 | 34s |  |
| Actor/ModActive/KvJournal.cp | проверен | 114 / 16 / 43 | 9 | 79s |  |
| Actor/ModActive/Rx.cp | проверен | 1177 / 31 / 2207 | 40 | 472s |  |
| Actor/ModActive/Seq.cp | проверен | 171 / 14 / 44 | 28 | 28s |  |
| Actor/ModActive/V.cp | проверен | 49 / 21 / 42 | 464 | 185s |  |
| Actor/ModActive/VDebug.cp | проверен | 68 / 22 / 73 | 14 | 183s |  |
| Actor/ModActive/VDebugView.cp | проверен | 3 / 7 / 3 | 25 | 53s | GUI |
| Actor/ModActive/VGrain.cp | проверен | 49 / 28 / 216 | 374 | 215s |  |
| Actor/ModActive/VHash.cp | проверен | 16 / 6 / 10 | 0 | 5s |  |
| Actor/ModActive/VJournal.cp | проверен | 52 / 32 / 14 | 22 | 45s |  |
| Actor/ModActive/VNet.cp | проверен | 138 / 23 / 91 | 34 | 170s |  |
| Actor/ModActive/VNetTcp.cp | проверен | 99 / 15 / 27 | 9 | 50s |  |
| Actor/ModActive/VOs.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Actor/ModActive/VOs__Lin.cp | проверен | 1 / 2 / 2 | 2 | 1s |  |
| Actor/ModActive/VOs__Win.cp | проверен | 10 / 1 / 3 | 5 | 1s |  |
| Actor/ModActive/VPersist.cp | проверен | 118 / 21 / 47 | 57 | 37s |  |
| Actor/ModActive/VRemind.cp | проверен | 7 / 13 / 13 | 49 | 12s |  |
| Actor/ModActive/VSec.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VSim.cp | проверен | 133 / 37 / 23 | 32 | 157s |  |
| Actor/ModActive/VSimNet.cp | проверен | 12 / 3 / 11 | 0 | 1s |  |
| Actor/ModActive/VStream.cp | проверен | 67 / 11 / 10 | 31 | 42s |  |
| Actor/ModActive/VTask.cp | проверен | 125 / 26 / 8 | 106 | 51s |  |
| Actor/ModActive/VTls.cp | проверен | 33 / 7 / 7 | 75 | 56s |  |
| Actor/ModActive/VWindow.cp | проверен | 41 / 32 / 24 | 1 | 81s |  |
| Actor_dev/Mod/Atomic.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/Dense.cp | проверен | 273 / 63 / 92 | 2 | 74s |  |
| Actor_dev/Mod/DenseStress.cp | проверен | 31 / 10 / 39 | 4 | 144s |  |
| Actor_dev/Mod/DenseUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/DenseUnloadCode.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Actor_dev/Mod/Flow.cp | проверен | 933 / 330 / 49 | 3 | 84s |  |
| Actor_dev/Mod/GdbProbe.cp | проверен | 29 / 11 / 33 | 0 | 10s |  |
| Actor_dev/Mod/GrainUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/GrainUnloadCode.cp | проверен | 0 / 14 / 1 | 0 | 0s |  |
| Actor_dev/Mod/LayoutProbe.cp | проверен | 18 / 7 / 93 | 99 | 568s |  |
| Actor_dev/Mod/Rx.cp | проверен | 1660 / 664 / 42 | 3 | 925s |  |
| Actor_dev/Mod/Seq.cp | проверен | 312 / 107 / 42 | 3 | 105s |  |
| Actor_dev/Mod/Swap.cp | проверен | 151 / 0 / 153 | 0 | 51s |  |
| Actor_dev/Mod/SwapArr1.cp | проверен | 278 / 5 / 1 | 0 | 6s |  |
| Actor_dev/Mod/SwapArr2.cp | проверен | 268 / 14 / 1 | 0 | 5s |  |
| Actor_dev/Mod/SwapArr3.cp | проверен | 62 / 3 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapGrid1.cp | проверен | 0 / 0 / 0 | 13 | 6s |  |
| Actor_dev/Mod/SwapGrid2.cp | проверен | 0 / 0 / 0 | 13 | 4s |  |
| Actor_dev/Mod/SwapHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK1.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK2.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapMsg.cp | проверен | 0 / 2 / 2 | 0 | 0s |  |
| Actor_dev/Mod/SwapRx1.cp | проверен | 576 / 323 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapRx2.cp | проверен | 576 / 323 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapRx3.cp | проверен | 576 / 323 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapSame.cp | проверен | 24 / 1 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSameB.cp | проверен | 36 / 2 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapSameUse.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSeq1.cp | проверен | 110 / 24 / 0 | 0 | 15s |  |
| Actor_dev/Mod/SwapSeq2.cp | проверен | 110 / 24 / 0 | 0 | 14s |  |
| Actor_dev/Mod/SwapV1.cp | проверен | 72 / 4 / 13 | 0 | 1s |  |
| Actor_dev/Mod/SwapV2.cp | проверен | 60 / 5 / 13 | 0 | 1s |  |
| Actor_dev/Mod/ThreadsLibc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/ThreadsProbe.cp | проверен | 67 / 17 / 7 | 14 | 36s |  |
| Actor_dev/Mod/V.cp | проверен | 165 / 11 / 48 | 19 | 179s |  |
| Actor_dev/Mod/VAnts.cp | проверен | 965 / 43 / 216 | 0 | 242s |  |
| Actor_dev/Mod/VAntsNet.cp | проверен | 67 / 43 / 8 | 65 | 138s |  |
| Actor_dev/Mod/VAntsStress.cp | проверен | 5 / 9 / 43 | 4 | 159s |  |
| Actor_dev/Mod/VAntsTest.cp | проверен | 18 / 5 / 23 | 2 | 13s |  |
| Actor_dev/Mod/VDebug.cp | проверен | 121 / 11 / 49 | 13 | 167s | GUI |
| Actor_dev/Mod/VDebugGui.cp | проверен | 14 / 4 / 4 | 1 | 4s | GUI |
| Actor_dev/Mod/VGrain.cp | проверен | 1356 / 61 / 86 | 6 | 376s |  |
| Actor_dev/Mod/VGrainLog.cp | проверен | 94 / 16 / 14 | 8 | 101s |  |
| Actor_dev/Mod/VGrainPar.cp | проверен | 2234 / 118 / 15 | 18 | 263s |  |
| Actor_dev/Mod/VGrainStress.cp | проверен | 182 / 17 / 68 | 4 | 268s |  |
| Actor_dev/Mod/VJournal.cp | проверен | 453 / 38 / 38 | 12 | 96s |  |
| Actor_dev/Mod/VNet.cp | проверен | 211 / 14 / 27 | 8 | 74s |  |
| Actor_dev/Mod/VNetTcp.cp | проверен | 60 / 4 / 37 | 0 | 68s |  |
| Actor_dev/Mod/VNode.cp | проверен | 110 / 14 / 1 | 9 | 49s |  |
| Actor_dev/Mod/VOs.cp | проверен | 27 / 14 / 28 | 0 | 5s |  |
| Actor_dev/Mod/VPar.cp | проверен | 432 / 7 / 6 | 191 | 215s |  |
| Actor_dev/Mod/VPersist.cp | проверен | 1123 / 151 / 1586 | 26 | 1756s |  |
| Actor_dev/Mod/VProf.cp | проверен | 58 / 3 / 11 | 7 | 13s |  |
| Actor_dev/Mod/VProfBench.cp | проверен | 29 / 0 / 0 | 3 | 2s |  |
| Actor_dev/Mod/VProfBenchOn.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Actor_dev/Mod/VProfBenchSamp.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/VRemind.cp | проверен | 314 / 14 / 141 | 3 | 214s |  |
| Actor_dev/Mod/VRemindStress.cp | проверен | 6 / 3 / 2 | 20 | 12s |  |
| Actor_dev/Mod/VSim.cp | проверен | 473 / 12 / 82 | 1 | 107s |  |
| Actor_dev/Mod/VSimNet.cp | проверен | 71 / 9 / 27 | 4 | 99s |  |
| Actor_dev/Mod/VStream.cp | проверен | 184 / 20 / 51 | 12 | 130s |  |
| Actor_dev/Mod/VStress.cp | проверен | 481 / 39 / 60 | 9 | 198s |  |
| Actor_dev/Mod/VStressUtil.cp | проверен | 10 / 7 / 10 | 0 | 2s |  |
| Actor_dev/Mod/VSup.cp | проверен | 253 / 13 / 71 | 0 | 64s |  |
| Actor_dev/Mod/VTask.cp | проверен | 118 / 1 / 77 | 0 | 48s |  |
| Actor_dev/Mod/VTls.cp | проверен | 38 / 4 / 20 | 81 | 122s |  |
| Actor_dev/Mod/VTlsData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/VWindow.cp | проверен | 406 / 27 / 29 | 9 | 199s |  |
| Actor_dev/Mod/VWorkers.cp | проверен | 6 / 4 / 1 | 17 | 5s |  |
| Actor_dev/Mod/ZeroProbe.cp | проверен | 106 / 5 / 16 | 7 | 34s |  |
| Actor_dev/Mod64/VGui.cp | проверен | 35 / 1 / 9 | 2 | 3s |  |
| Aitools/Mod/ExportBlackBox.cp | проверен | 12 / 3 / 5 | 5 | 5s | GUI |
| Aitools/Mod/ImportCp.cp | проверен | 11 / 2 / 19 | 1 | 16s | GUI |
| Async/Mod64/WinSock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Async/Mod64Active/Computon.cp | проверен | 69 / 17 / 11 | 31 | 29s |  |
| Async/Mod64Active/Mpi.cp | проверен | 16 / 9 / 1 | 10 | 41s |  |
| Async/Mod64Active/Work.cp | проверен | 5 / 0 / 1 | 5 | 0s |  |
| Async/Mod64Active/WorkLin.cp | проверен | 18 / 0 / 2 | 10 | 1s |  |
| Async/ModActive/Chan.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Async/ModActive/Event.cp | проверен | 180 / 158 / 15 | 4 | 88s |  |
| Async/ModActive/IO.cp | проверен | 13 / 2 / 10 | 0 | 5s |  |
| Async/ModActive/Once.cp | проверен | 102 / 3 / 0 | 0 | 1s |  |
| Async/ModActive/Proto.cp | проверен | 136 / 34 / 30 | 4 | 85s |  |
| Async/ModActive/Select.cp | проверен | 115 / 18 / 19 | 14 | 18s |  |
| Async/ModActive/Stm.cp | проверен | 94 / 148 / 42 | 15 | 112s |  |
| Async_dev/Mod/Channels.cp | проверен | 217 / 20 / 104 | 0 | 51s |  |
| Async_dev/Mod/CtxChan.cp | проверен | 320 / 10 / 102 | 0 | 45s |  |
| Async_dev/Mod/CtxSleep.cp | проверен | 72 / 5 / 19 | 0 | 4s |  |
| Async_dev/Mod/Events.cp | проверен | 359 / 9 / 757 | 3 | 253s |  |
| Async_dev/Mod/IO.cp | проверен | 174 / 3 / 75 | 0 | 115s |  |
| Async_dev/Mod/Poller.cp | проверен | 167 / 9 / 73 | 1 | 751s |  |
| Async_dev/Mod/Protocol.cp | проверен | 70 / 10 / 55 | 0 | 31s |  |
| Async_dev/Mod/Stm.cp | проверен | 80 / 10 / 26 | 27 | 13s |  |
| Async_dev/Mod64/Bench.cp | проверен | 176 / 12 / 134 | 5 | 56s |  |
| Async_dev/Mod64/Computons.cp | проверен | 113 / 4 / 55 | 3 | 41s |  |
| Async_dev/Mod64/Mpi.cp | проверен | 27 / 1 / 13 | 0 | 6s |  |
| Async_dev/Mod64/Stacks.cp | проверен | 100 / 6 / 59 | 1 | 29s |  |
| Async_dev/Mod64/Workers.cp | проверен | 7 / 0 / 17 | 3 | 35s |  |
| Async_dev/Mod64Active/WinWorkers.cp | проверен | 7 / 0 / 17 | 3 | 56s |  |
| Cas/Mod/Change.cp | проверен | 31 / 14 / 6 | 11 | 71s |  |
| Cas/Mod/Chunk.cp | проверен | 32 / 3 / 0 | 0 | 15s |  |
| Cas/Mod/Files.cp | проверен | 22 / 3 / 14 | 4 | 1s |  |
| Cas/Mod/Hash.cp | проверен | 94 / 7 / 67 | 1 | 95s |  |
| Cas/Mod/Store.cp | проверен | 83 / 4 / 7 | 0 | 4s |  |
| Cas/Mod/Tree.cp | проверен | 62 / 11 / 15 | 1 | 34s |  |
| Cas_dev/Mod/Bench.cp | проверен | 7 / 0 / 2 | 4 | 7s |  |
| Cas_dev/Mod/Change.cp | проверен | 28 / 6 / 46 | 0 | 4s |  |
| Cas_dev/Mod/Chunk.cp | проверен | 9 / 1 / 0 | 8 | 32s |  |
| Cas_dev/Mod/Hash.cp | проверен | 50 / 7 / 20 | 1 | 2s |  |
| Cas_dev/Mod/Store.cp | проверен | 130 / 9 / 71 | 1 | 14s |  |
| Cas_dev/Mod/Tree.cp | проверен | 28 / 5 / 17 | 9 | 46s |  |
| Check/Mod/CCallAlias.cp | проверен | 2 / 0 / 22 | 0 | 1s |  |
| Check/Mod/Callback64.cp | проверен | 0 / 2 / 1 | 2 | 1s |  |
| Check/Mod/Callback64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Callback64Native.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Callback64Probe.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Charts.cp | проверен | 1385 / 10 / 701 | 0 | 256s | GUI |
| Check/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Check/Mod/CodeDataGap.cp | проверен | 12 / 0 / 4 | 0 | 1s |  |
| Check/Mod/Combo.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Compiler64.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Check/Mod/DialogGet.cp | проверен | 0 / 1 / 0 | 5 | 1s |  |
| Check/Mod/Elf64.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Elf64State.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Files64.cp | проверен | 7 / 1 / 2 | 0 | 0s |  |
| Check/Mod/HeapSpy.cp | проверен | 16 / 0 / 0 | 1 | 4s | GUI |
| Check/Mod/HeapSpyAuto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/HrKernel32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/HrTest.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/HrUser32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/InsistentActions.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Kernel2.cp | проверен | 30 / 1 / 0 | 3 | 56s |  |
| Check/Mod/Librarian.cp | проверен | 4 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod/LinDrag64.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Check/Mod/LinDragAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk3.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/LinGtk3Auto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4.cp | проверен | 17 / 0 / 4 | 9 | 75s | GUI |
| Check/Mod/LinGtk4Auto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4Manual.cp | проверен | 1 / 0 / 1 | 0 | 1s |  |
| Check/Mod/LinGui64.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Check/Mod/LinGuiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinHeap64.cp | проверен | 4 / 1 / 0 | 6 | 1s |  |
| Check/Mod/LinMath64.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinPrinting.cp | проверен | 0 / 0 / 3 | 3 | 16s | GUI |
| Check/Mod/LinPrintingAuto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinScroll.cp | проверен | 0 / 0 / 0 | 1 | 2s | GUI |
| Check/Mod/LinScrollAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinSignalApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinSignals.cp | проверен | 10 / 4 / 8 | 1 | 1s |  |
| Check/Mod/LinTextDrag.cp | проверен | 0 / 0 / 2 | 1 | 1s | GUI |
| Check/Mod/LinTextDragAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LoaderBroken.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Check/Mod/LoaderDep.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Check/Mod/LoaderLegacy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LoaderPlugin.cp | заблокирован | процедура импорта `N.RtlLookupFunctionEntry` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/LoaderState.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Log.cp | проверен | 46 / 13 / 103 | 0 | 98s |  |
| Check/Mod/Loop.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Check/Mod/Math64.cp | проверен | 0 / 2 / 0 | 19 | 0s |  |
| Check/Mod/MaxMemory.cp | проверен | 13 / 0 / 1 | 0 | 1s |  |
| Check/Mod/MdiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/MdiColorAuto32.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/MdiFramework64.cp | проверен | 1 / 0 / 0 | 1 | 26s | GUI |
| Check/Mod/Multiline.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Pe64Dep.cp | проверен | 0 / 2 / 0 | 0 | 5s |  |
| Check/Mod/Pe64Main.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64MainGui.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64User32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResourceApi64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResources32.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/PeResources64.cp | проверен | 1 / 0 / 5 | 0 | 1s |  |
| Check/Mod/Position.cp | проверен | 0 / 0 / 0 | 3 | 1s | GUI |
| Check/Mod/RastersPng.cp | проверен | 3 / 1 / 2 | 2 | 0s | GUI |
| Check/Mod/RealFormat64.cp | проверен | 0 / 1 / 2 | 1 | 0s |  |
| Check/Mod/SandBox.cp | проверен | 2 / 1 / 1 | 2 | 1s |  |
| Check/Mod/Selectors.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/SymLinks.cp | проверен | 12 / 2 / 4 | 0 | 2s |  |
| Check/Mod/TestHr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/TimedExecute.cp | проверен | 0 / 0 / 3 | 0 | 1s |  |
| Check/Mod/Wheeler.cp | проверен | 350 / 2 / 4 | 0 | 10s | GUI |
| Check/Mod/WinApi64.cp | заблокирован | тип импорта `A.IMAGE_OPTIONAL_HEADER64` не выражен в заглушке |  |  |  |
| Check/Mod/WinBitmapLayout64.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Check/Mod/WinCFrames64.cp | проверен | 4 / 2 / 0 | 1 | 10s | GUI |
| Check/Mod/WinCFramesLayout64.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Check/Mod/WinClipboard64.cp | проверен | 2 / 1 / 1 | 3 | 38s | GUI |
| Check/Mod/WinClipboardConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinColor32.cp | проверен | 0 / 0 / 0 | 5 | 10s | GUI |
| Check/Mod/WinColor64.cp | проверен | 0 / 1 / 0 | 3 | 12s | GUI |
| Check/Mod/WinCtlLayout64.cp | проверен | 0 / 0 / 0 | 0 | 2s |  |
| Check/Mod/WinDrag64.cp | проверен | 4 / 3 / 16 | 8 | 129s | GUI |
| Check/Mod/WinDragConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinDragProbe64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/WinExternal64.cp | проверен | 0 / 0 / 1 | 3 | 13s | GUI |
| Check/Mod/WinExternalConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinFiles64.cp | проверен | 57 / 7 / 58 | 2 | 104s |  |
| Check/Mod/WinFilesLong64.cp | проверен | 47 / 7 / 39 | 11 | 120s |  |
| Check/Mod/WinFramework64.cp | проверен | 6 / 0 / 3 | 1 | 92s | GUI |
| Check/Mod/WinFrameworkAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinGui64.cp | проверен | 0 / 0 / 0 | 0 | 5s |  |
| Check/Mod/WinGuiConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinHeap64.cp | проверен | 5 / 2 / 3 | 6 | 18s | GUI |
| Check/Mod/WinHeapConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinKernel64.cp | проверен | 0 / 3 / 0 | 1 | 3s |  |
| Check/Mod/WinKernel64Recovery.cp | проверен | 0 / 4 / 1 | 2 | 3s |  |
| Check/Mod/WinKernel64Recursive.cp | проверен | 0 / 2 / 0 | 0 | 1s |  |
| Check/Mod/WinLoader64.cp | заблокирован | процедура импорта `WinKernel.WkWrite` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinMMLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinMath64.cp | проверен | 0 / 1 / 0 | 1 | 1s |  |
| Check/Mod/WinNetLayout64.cp | проверен | 0 / 0 / 0 | 0 | 2s |  |
| Check/Mod/WinPrinting64.cp | проверен | 0 / 1 / 0 | 2 | 12s | GUI |
| Check/Mod/WinProfiler64.cp | проверен | 8 / 9 / 9 | 0 | 26s |  |
| Check/Mod/WinProfilerAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinRealFormat64.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Check/Mod/WinStartup64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinSubsystem64.cp | проверен | 0 / 0 / 0 | 2 | 13s |  |
| Check/Mod/WinV24Layout64.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Check/Mod/WindowsTitles.cp | проверен | 1 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod64/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Com/Mod/Aggregate.cp | проверен | 9 / 0 / 7 | 3 | 12s |  |
| Com/Mod/Connect.cp | проверен | 143 / 10 / 6 | 14 | 101s |  |
| Com/Mod/Debug.cp | проверен | 21 / 1 / 0 | 9 | 86s | GUI |
| Com/Mod/Enum.cp | проверен | 109 / 10 / 12 | 4 | 54s |  |
| Com/Mod/EnumRect.cp | проверен | 33 / 1 / 2 | 0 | 11s |  |
| Com/Mod/InterfaceGen.cp | проверен | 0 / 0 / 0 | 9 | 24s | GUI |
| Com/Mod/Koala.cp | проверен | 0 / 2 / 0 | 2 | 8s |  |
| Com/Mod/KoalaDll.cp | проверен | 0 / 3 / 0 | 2 | 8s |  |
| Com/Mod/KoalaExe.cp | проверен | 0 / 3 / 0 | 5 | 9s |  |
| Com/Mod/KoalaTst.cp | проверен | 6 / 1 / 0 | 1 | 10s |  |
| Com/Mod/Object.cp | проверен | 51 / 16 / 10 | 8 | 24s |  |
| Com/Mod/PhoneBook.cp | проверен | 13 / 5 / 3 | 3 | 20s |  |
| Com/Mod/PhoneBookActiveX.cp | проверен | 31 / 7 / 14 | 3 | 34s |  |
| Com/Mod/PhoneBookClient.cp | проверен | 0 / 0 / 0 | 1 | 14s |  |
| Com/Mod/Tools.cp | проверен | 0 / 0 / 0 | 20 | 8s |  |
| Com/Mod/TypeLibs.cp | проверен | 19 / 4 / 76 | 26 | 113s | GUI |
| Comm/Mod/ObxStreamsClient.cp | проверен | 34 / 2 / 7 | 1 | 5s | GUI |
| Comm/Mod/ObxStreamsServer.cp | проверен | 17 / 2 / 8 | 1 | 7s | GUI |
| Comm/Mod/Streams.cp | проверен | 0 / 4 / 2 | 0 | 6s |  |
| Comm/Mod/TCP.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Comm/Mod/TCP__Fbsd.cp | проверен | 91 / 15 / 22 | 7 | 16s |  |
| Comm/Mod/TCP__Lin.cp | проверен | 76 / 15 / 17 | 8 | 16s |  |
| Comm/Mod/TCP__Nbsd.cp | проверен | 91 / 15 / 22 | 7 | 17s |  |
| Comm/Mod/TCP__Obsd.cp | проверен | 91 / 15 / 22 | 7 | 17s |  |
| Comm/Mod/TCP__Win.cp | проверен | 69 / 14 / 16 | 9 | 86s |  |
| Comm/Mod/V24.cp | проверен | 0 / 10 / 0 | 5 | 1s |  |
| Comm/Mod/V24__Fbsd.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Lin.cp | проверен | 54 / 19 / 17 | 1 | 4s |  |
| Comm/Mod/V24__Nbsd.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Obsd.cp | проверен | 54 / 19 / 17 | 1 | 2s |  |
| Comm/Mod/V24__Win.cp | проверен | 86 / 34 / 18 | 1 | 25s |  |
| Comm_dev/Mod/Fixes.cp | проверен | 19 / 0 / 13 | 0 | 6s |  |
| Comm_dev/Mod/FixesLin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Comm_dev/Mod64/Resolver.cp | проверен | 3 / 0 / 9 | 1 | 2s |  |
| Cons/Mod/Compiler.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Cons/Mod/Fonts.cp | проверен | 4 / 4 / 2 | 0 | 6s | GUI |
| Cons/Mod/Interp.cp | проверен | 1 / 2 / 6 | 4 | 11s | GUI |
| Cons/Mod/Log.cp | проверен | 19 / 2 / 9 | 2 | 11s |  |
| Cons/Mod/Windows.cp | проверен | 14 / 35 / 2 | 1 | 9s | GUI |
| Crypto/Mod/AES.cp | проверен | 247 / 2 / 423 | 4 | 207s |  |
| Crypto/Mod/ARC4.cp | проверен | 53 / 16 / 2 | 1 | 8s |  |
| Crypto/Mod/ASN1.cp | проверен | 111 / 7 / 10 | 1 | 61s |  |
| Crypto/Mod/AesNi.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/AosBIT.cp | проверен | 43 / 30 / 1 | 9 | 16s |  |
| Crypto/Mod/AosBigNumbers.cp | проверен | 192 / 70 / 119 | 40 | 199s |  |
| Crypto/Mod/AosClock.cp | проверен | 26 / 1 / 12 | 0 | 3s |  |
| Crypto/Mod/AosCommStreams.cp | проверен | 9 / 5 / 0 | 6 | 0s |  |
| Crypto/Mod/AosCompat.cp | проверен | 67 / 53 / 3 | 43 | 34s |  |
| Crypto/Mod/AosDates.cp | проверен | 222 / 35 / 159 | 3 | 210s |  |
| Crypto/Mod/AosFileStreams.cp | проверен | 56 / 17 / 12 | 9 | 7s |  |
| Crypto/Mod/AosIP.cp | проверен | 92 / 0 / 25 | 3 | 25s |  |
| Crypto/Mod/AosPipes.cp | проверен | 35 / 23 / 80 | 3 | 116s |  |
| Crypto/Mod/AosRandom.cp | проверен | 188 / 15 / 2 | 4 | 136s |  |
| Crypto/Mod/AosRealConversions.cp | проверен | 0 / 7 / 0 | 7 | 0s |  |
| Crypto/Mod/AosStreams.cp | проверен | 90 / 11 / 2307 | 63 | 135s |  |
| Crypto/Mod/AosStrings.cp | проверен | 106 / 26 / 1247 | 17 | 151s |  |
| Crypto/Mod/AosTCP.cp | проверен | 24 / 2 / 0 | 2 | 1s |  |
| Crypto/Mod/Arch.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Crypto/Mod/Base64.cp | проверен | 144 / 26 / 38 | 0 | 19s |  |
| Crypto/Mod/Blowfish.cp | проверен | 350 / 6 / 8 | 8 | 66s |  |
| Crypto/Mod/CAST.cp | проверен | 666 / 18 / 582 | 6 | 189s |  |
| Crypto/Mod/ChaCha20.cp | проверен | 78 / 4 / 110 | 5 | 69s |  |
| Crypto/Mod/Ciphers.cp | проверен | 72 / 11 / 17 | 2 | 12s |  |
| Crypto/Mod/Cnsa.cp | проверен | 39 / 8 / 51 | 1 | 30s |  |
| Crypto/Mod/DES.cp | проверен | 241 / 6 / 30 | 4 | 25s |  |
| Crypto/Mod/DES3.cp | проверен | 35 / 4 / 0 | 4 | 0s |  |
| Crypto/Mod/DiffieHellman.cp | проверен | 14 / 2 / 0 | 2 | 23s |  |
| Crypto/Mod/EC.cp | проверен | 159 / 30 / 59 | 19 | 107s |  |
| Crypto/Mod/ECDSA.cp | проверен | 85 / 9 / 5 | 0 | 5s |  |
| Crypto/Mod/Ed25519.cp | проверен | 225 / 6 / 33 | 0 | 137s |  |
| Crypto/Mod/FieldElement.cp | проверен | 123 / 4 / 0 | 7 | 4s |  |
| Crypto/Mod/Fortuna.cp | проверен | 100 / 36 / 39 | 7 | 118s |  |
| Crypto/Mod/FortunaRng.cp | проверен | 119 / 28 / 43 | 8 | 69s |  |
| Crypto/Mod/Gcm.cp | проверен | 117 / 18 / 13 | 18 | 190s |  |
| Crypto/Mod/HKDF.cp | проверен | 37 / 0 / 17 | 0 | 12s |  |
| Crypto/Mod/HMAC.cp | проверен | 64 / 8 / 18 | 0 | 6s |  |
| Crypto/Mod/Hashes.cp | проверен | 4 / 3 / 0 | 2 | 1s |  |
| Crypto/Mod/IDEA.cp | проверен | 25 / 10 / 136 | 6 | 241s |  |
| Crypto/Mod/KeccakF1600.cp | проверен | 167 / 4 / 7 | 7 | 65s |  |
| Crypto/Mod/KeccakSponge.cp | проверен | 102 / 20 / 35 | 0 | 46s |  |
| Crypto/Mod/LMS.cp | проверен | 346 / 28 / 418 | 11 | 196s |  |
| Crypto/Mod/MD5.cp | проверен | 41 / 2 / 66 | 3 | 32s |  |
| Crypto/Mod/MLDSA.cp | проверен | 64 / 8 / 206 | 32 | 165s |  |
| Crypto/Mod/MLKEM.cp | проверен | 85 / 49 / 88 | 21 | 324s |  |
| Crypto/Mod/ModExp.cp | проверен | 5 / 2 / 2 | 4 | 33s |  |
| Crypto/Mod/MontAsm.cp | проверен | 9 / 7 / 0 | 3 | 1s |  |
| Crypto/Mod/OcspFetch.cp | проверен | 105 / 7 / 26 | 3 | 56s |  |
| Crypto/Mod/OsRandom.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/OsRandom__Lin.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Crypto/Mod/OsRandom__Win.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Crypto/Mod/PKCS1.cp | проверен | 123 / 15 / 102 | 0 | 74s |  |
| Crypto/Mod/PKCS8.cp | проверен | 193 / 47 / 65 | 3 | 285s |  |
| Crypto/Mod/PSS.cp | проверен | 190 / 7 / 168 | 0 | 212s |  |
| Crypto/Mod/Primes.cp | проверен | 61 / 5 / 34 | 4 | 142s |  |
| Crypto/Mod/RSA.cp | проверен | 180 / 15 / 51 | 0 | 18s |  |
| Crypto/Mod/SHA1.cp | проверен | 0 / 16 / 115 | 5 | 133s |  |
| Crypto/Mod/SHA256.cp | проверен | 4 / 4 / 102 | 6 | 571s |  |
| Crypto/Mod/SHA3.cp | проверен | 5 / 3 / 1 | 4 | 1s |  |
| Crypto/Mod/SHA384.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/SHA512.cp | проверен | 274 / 3 / 45 | 0 | 134s |  |
| Crypto/Mod/SLHDSA.cp | проверен | 389 / 60 / 107 | 27 | 178s |  |
| Crypto/Mod/Sha512Sse.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/SigState.cp | проверен | 114 / 20 / 8 | 2 | 10s |  |
| Crypto/Mod/TCPServices.cp | проверен | 16 / 5 / 7 | 3 | 6s |  |
| Crypto/Mod/TLS.cp | проверен | 49 / 2 / 861 | 285 | 209s |  |
| Crypto/Mod/TLSPush.cp | проверен | 108 / 26 / 19 | 8 | 13s |  |
| Crypto/Mod/TLSStream.cp | проверен | 7 / 4 / 3 | 5 | 2s |  |
| Crypto/Mod/Utils.cp | проверен | 342 / 122 / 49 | 1 | 113s |  |
| Crypto/Mod/X25519.cp | проверен | 146 / 5 / 13 | 0 | 223s |  |
| Crypto/Mod/X509.cp | проверен | 542 / 17 / 45 | 63 | 145s |  |
| Crypto/Mod/XMSS.cp | проверен | 491 / 32 / 55 | 19 | 113s |  |
| Crypto/Mod64/Arch.cp | проверен | 0 / 1 / 0 | 2 | 1s |  |
| Crypto_dev/Mod/Arch.cp | проверен | 35 / 3 / 24 | 4 | 60s |  |
| Crypto_dev/Mod/BigNumbers.cp | проверен | 81 / 12 / 147 | 8 | 149s |  |
| Crypto_dev/Mod/ChaCha20.cp | проверен | 31 / 4 / 13 | 3 | 3s |  |
| Crypto_dev/Mod/Ciphers.cp | проверен | 150 / 2 / 41 | 0 | 14s |  |
| Crypto_dev/Mod/Cnsa.cp | проверен | 16 / 3 / 6 | 0 | 2s |  |
| Crypto_dev/Mod/DH.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/EC.cp | проверен | 101 / 4 / 61 | 1 | 11s |  |
| Crypto_dev/Mod/ECDSA.cp | проверен | 72 / 5 / 70 | 2 | 8s |  |
| Crypto_dev/Mod/Ed25519.cp | проверен | 7 / 4 / 10 | 2 | 1s |  |
| Crypto_dev/Mod/Gcm.cp | проверен | 43 / 2 / 4 | 3 | 1s |  |
| Crypto_dev/Mod/HKDF.cp | проверен | 6 / 2 / 1 | 4 | 1s |  |
| Crypto_dev/Mod/HMAC.cp | проверен | 108 / 4 / 10 | 2 | 3s |  |
| Crypto_dev/Mod/Hashes.cp | проверен | 103 / 3 / 46 | 0 | 6s |  |
| Crypto_dev/Mod/HeapHist.cp | проверен | 11 / 3 / 10 | 4 | 21s |  |
| Crypto_dev/Mod/Hosts.cp | проверен | 48 / 33 / 5 | 1 | 61s |  |
| Crypto_dev/Mod/LMS.cp | проверен | 155 / 23 / 175 | 5 | 79s |  |
| Crypto_dev/Mod/LMSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSA.cp | проверен | 98 / 10 / 152 | 14 | 208s |  |
| Crypto_dev/Mod/MLDSACerts.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSAData.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/MLKEM.cp | проверен | 44 / 8 / 49 | 11 | 87s |  |
| Crypto_dev/Mod/MLKEMData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/O35.cp | проверен | 13 / 5 / 37 | 6 | 417s |  |
| Crypto_dev/Mod/O35Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/Ocsp.cp | проверен | 42 / 2 / 30 | 2 | 137s |  |
| Crypto_dev/Mod/OcspAia.cp | проверен | 79 / 8 / 37 | 2 | 156s |  |
| Crypto_dev/Mod/OcspAiaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OcspData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OsRandom.cp | проверен | 26 / 2 / 3 | 0 | 13s |  |
| Crypto_dev/Mod/PKCS1.cp | проверен | 40 / 2 / 3 | 0 | 2s |  |
| Crypto_dev/Mod/PKCS8.cp | проверен | 29 / 9 / 5 | 19 | 6s |  |
| Crypto_dev/Mod/PKCS8Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/PRF.cp | проверен | 28 / 2 / 2 | 1 | 1s |  |
| Crypto_dev/Mod/PSS.cp | проверен | 35 / 3 / 17 | 2 | 2s |  |
| Crypto_dev/Mod/RSA.cp | проверен | 17 / 0 / 8 | 0 | 4s |  |
| Crypto_dev/Mod/SHA512.cp | проверен | 69 / 3 / 12 | 2 | 15s |  |
| Crypto_dev/Mod/SLHDSA.cp | проверен | 26 / 9 / 39 | 22 | 31s |  |
| Crypto_dev/Mod/SLHDSAData.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Crypto_dev/Mod/SlhCerts.cp | проверен | 203 / 11 / 243 | 1 | 108s |  |
| Crypto_dev/Mod/TLS.cp | проверен | 33 / 2 / 7 | 0 | 10s |  |
| Crypto_dev/Mod/TLS13.cp | проверен | 135 / 2 / 4 | 0 | 14s |  |
| Crypto_dev/Mod/TLS13Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TLSServer.cp | проверен | 21 / 0 / 14 | 0 | 27s |  |
| Crypto_dev/Mod/TLSWeb.cp | проверен | 35 / 4 / 9 | 3 | 52s |  |
| Crypto_dev/Mod/Timing.cp | проверен | 29 / 1 / 9 | 0 | 7s |  |
| Crypto_dev/Mod/TlsMem.cp | проверен | 8 / 3 / 19 | 4 | 74s |  |
| Crypto_dev/Mod/TlsMlDsa.cp | проверен | 40 / 5 / 51 | 7 | 442s |  |
| Crypto_dev/Mod/TlsMlDsaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TlsPush.cp | проверен | 105 / 7 / 233 | 11 | 188s |  |
| Crypto_dev/Mod/TlsResume.cp | проверен | 60 / 12 / 128 | 41 | 206s |  |
| Crypto_dev/Mod/TlsSlh.cp | проверен | 10 / 2 / 6 | 7 | 13s |  |
| Crypto_dev/Mod/X25519.cp | проверен | 65 / 3 / 5 | 0 | 9s |  |
| Crypto_dev/Mod/X509.cp | проверен | 39 / 0 / 13 | 8 | 5s |  |
| Crypto_dev/Mod/X509Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Modern.cp | проверен | 7 / 0 / 10 | 0 | 0s |  |
| Crypto_dev/Mod/X509ModernData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Slh.cp | проверен | 60 / 9 / 18 | 2 | 20s |  |
| Crypto_dev/Mod/X509SlhData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/XMSS.cp | проверен | 295 / 29 / 173 | 8 | 170s |  |
| Crypto_dev/Mod/XMSSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Ctl/Mod/ADODB.cp | проверен | 0 / 0 / 0 | 82 | 10s |  |
| Ctl/Mod/Access9.cp | проверен | 0 / 0 / 0 | 358 | 117s |  |
| Ctl/Mod/C.cp | заблокирован | field WinOleAut.EXCEPINFO.pfnDeferredFillIn has an unsupported type: unknown type 'EXCEPINFO' |  |  |  |
| Ctl/Mod/DAO36.cp | проверен | 0 / 0 / 0 | 173 | 17s |  |
| Ctl/Mod/Excel9.cp | проверен | 38 / 26 / 6 | 1321 | 223s |  |
| Ctl/Mod/Graph9.cp | проверен | 0 / 0 / 0 | 253 | 42s |  |
| Ctl/Mod/MSForms.cp | проверен | 10 / 20 / 0 | 192 | 34s |  |
| Ctl/Mod/Office.cp | проверен | 1 / 2 / 0 | 230 | 47s |  |
| Ctl/Mod/OfficeBinder.cp | проверен | 0 / 0 / 0 | 18 | 4s |  |
| Ctl/Mod/Outlook9.cp | проверен | 28 / 28 / 4 | 475 | 50s |  |
| Ctl/Mod/PowerPoint9.cp | проверен | 0 / 0 / 0 | 663 | 47s |  |
| Ctl/Mod/StdType.cp | проверен | 0 / 0 / 0 | 6 | 3s |  |
| Ctl/Mod/T.cp | проверен | 316 / 22 / 110 | 39 | 116s |  |
| Ctl/Mod/VBIDE.cp | проверен | 5 / 3 / 4 | 141 | 11s |  |
| Ctl/Mod/Word9.cp | проверен | 5 / 8 / 0 | 1248 | 203s |  |
| Demo/Mod64/ExternalVariable.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Demo/Mod64/FixCFloatWin.cp | проверен | 15 / 2 / 6 | 3 | 10s |  |
| Demo/Mod64/FixCFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/FixCFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/MD5.cp | проверен | 18 / 4 / 70 | 2 | 67s | GUI |
| Demo/Mod64/Parameters.cp | проверен | 12 / 1 / 2 | 0 | 2s | GUI |
| Demo/ModActive/Ants.cp | проверен | 198 / 37 / 282 | 45 | 179s | GUI |
| Demo/ModActive/Barber.cp | проверен | 141 / 7 / 6 | 0 | 3s |  |
| Demo/ModActive/Boring.cp | проверен | 23 / 1 / 7 | 0 | 3s |  |
| Demo/ModActive/Buffer.cp | проверен | 80 / 4 / 5 | 0 | 2s |  |
| Demo/ModActive/Group.cp | проверен | 24 / 5 / 7 | 0 | 1s |  |
| Demo/ModActive/ModuleMonitor.cp | проверен | 106 / 4 / 9 | 0 | 4s |  |
| Demo/ModActive/Philo.cp | проверен | 40 / 3 / 9 | 0 | 3s |  |
| Demo/ModActive/PingPong.cp | проверен | 17 / 2 / 7 | 0 | 3s |  |
| Demo/ModActive/Pipeline.cp | проверен | 52 / 4 / 14 | 0 | 7s |  |
| Demo/ModActive/ReaderWriter.cp | проверен | 58 / 7 / 13 | 0 | 4s |  |
| Demo/ModActive/SelectTimeout.cp | проверен | 25 / 0 / 3 | 0 | 1s |  |
| Demo/ModActive/Sieve.cp | проверен | 20 / 2 / 8 | 0 | 2s |  |
| Demo/ModActive/Support.cp | проверен | 0 / 0 / 3 | 0 | 0s |  |
| Demo/ModActive/WorkerPool.cp | проверен | 37 / 2 / 8 | 0 | 4s |  |
| Demo_dev/Mod/Examples.cp | проверен | 6 / 0 / 3 | 0 | 1s |  |
| Demo_dev/Mod/Gui.cp | проверен | 91 / 7 / 12 | 0 | 5s |  |
| Dev/Mod/AlienTool.cp | проверен | 5 / 1 / 1 | 2 | 4s | GUI |
| Dev/Mod/Analyzer.cp | проверен | 28 / 5 / 1 | 51 | 100s | GUI |
| Dev/Mod/BootLinker.cp | проверен | 12 / 8 / 11 | 3 | 45s |  |
| Dev/Mod/Browser.cp | проверен | 46 / 18 / 6 | 43 | 181s | GUI |
| Dev/Mod/CPB.cp | проверен | 153 / 57 / 317 | 43 | 129s |  |
| Dev/Mod/CPC486.cp | проверен | 226 / 51 / 370 | 74 | 259s |  |
| Dev/Mod/CPCamd64.cp | проверен | 283 / 66 / 420 | 83 | 256s |  |
| Dev/Mod/CPE.cp | проверен | 133 / 120 / 448 | 32 | 153s |  |
| Dev/Mod/CPH.cp | проверен | 27 / 7 / 6 | 11 | 35s |  |
| Dev/Mod/CPL486.cp | проверен | 225 / 84 / 954 | 11 | 406s |  |
| Dev/Mod/CPLamd64.cp | проверен | 155 / 49 / 184 | 46 | 389s |  |
| Dev/Mod/CPM.cp | проверен | 106 / 89 / 224 | 19 | 302s | GUI |
| Dev/Mod/CPP.cp | проверен | 80 / 11 / 24 | 28 | 141s |  |
| Dev/Mod/CPS.cp | проверен | 3 / 0 / 3 | 3 | 2s |  |
| Dev/Mod/CPT.cp | проверен | 65 / 16 / 6 | 46 | 94s |  |
| Dev/Mod/CPUnwind.cp | проверен | 28 / 9 / 3 | 0 | 4s |  |
| Dev/Mod/CPV486.cp | проверен | 64 / 14 / 25 | 49 | 142s |  |
| Dev/Mod/CPVamd64.cp | проверен | 64 / 14 / 26 | 51 | 144s |  |
| Dev/Mod/Chmod__Fbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Lin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Nbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Obsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Cmds.cp | проверен | 27 / 2 / 1 | 5 | 43s | GUI |
| Dev/Mod/Commanders.cp | проверен | 33 / 4 / 22 | 65 | 119s | GUI |
| Dev/Mod/Compiler.cp | проверен | 1 / 1 / 1 | 27 | 98s | GUI |
| Dev/Mod/Compiler64.cp | проверен | 1 / 1 / 1 | 27 | 103s | GUI |
| Dev/Mod/Debug.cp | проверен | 14 / 8 / 21 | 95 | 102s | GUI |
| Dev/Mod/Decoder386.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Dev/Mod/Dependencies.cp | проверен | 74 / 16 / 134 | 113 | 173s | GUI |
| Dev/Mod/HeapSpy.cp | проверен | 9 / 5 / 3 | 55 | 13s | GUI |
| Dev/Mod/Inspector.cp | проверен | 5 / 2 / 13 | 24 | 28s | GUI |
| Dev/Mod/Librarian.cp | проверен | 6 / 3 / 3 | 3 | 9s |  |
| Dev/Mod/LinkChk.cp | проверен | 10 / 4 / 13 | 10 | 35s | GUI |
| Dev/Mod/Linker.cp | проверен | 53 / 33 / 38 | 31 | 139s |  |
| Dev/Mod/Linker1.cp | проверен | 0 / 0 / 1 | 11 | 6s |  |
| Dev/Mod/LnkBase.cp | проверен | 55 / 47 / 101 | 16 | 94s |  |
| Dev/Mod/LnkLoad.cp | проверен | 35 / 20 / 9 | 16 | 6s |  |
| Dev/Mod/LnkLoad64.cp | проверен | 44 / 20 / 7 | 17 | 27s |  |
| Dev/Mod/LnkResources.cp | проверен | 62 / 25 / 21 | 12 | 87s |  |
| Dev/Mod/LnkWriteElf.cp | проверен | 22 / 17 / 41 | 21 | 259s |  |
| Dev/Mod/LnkWriteElf64.cp | проверен | 129 / 16 / 194 | 1 | 86s |  |
| Dev/Mod/LnkWriteElfStatic.cp | проверен | 30 / 17 / 50 | 2 | 52s |  |
| Dev/Mod/LnkWritePe.cp | проверен | 29 / 18 / 25 | 14 | 111s |  |
| Dev/Mod/Markers.cp | проверен | 57 / 10 / 31 | 58 | 123s | GUI |
| Dev/Mod/ModMap.cp | проверен | 12 / 1 / 11 | 2 | 1s |  |
| Dev/Mod/MsgSpy.cp | проверен | 2 / 2 / 0 | 345 | 134s | GUI |
| Dev/Mod/Packer.cp | проверен | 32 / 6 / 14 | 9 | 134s | GUI |
| Dev/Mod/Profiler.cp | проверен | 39 / 26 / 6 | 14 | 108s | GUI |
| Dev/Mod/Profiler__Lin.cp | проверен | 0 / 1 / 1 | 8 | 1s |  |
| Dev/Mod/Profiler__Win.cp | проверен | 0 / 0 / 3 | 0 | 9s |  |
| Dev/Mod/RBrowser.cp | проверен | 20 / 10 / 32 | 16 | 102s | GUI |
| Dev/Mod/References.cp | проверен | 10 / 3 / 13 | 6 | 89s | GUI |
| Dev/Mod/Search.cp | проверен | 8 / 2 / 7 | 9 | 26s | GUI |
| Dev/Mod/Selectors.cp | проверен | 289 / 7 / 36 | 36 | 59s | GUI |
| Dev/Mod/SubTool.cp | проверен | 1 / 0 / 6 | 4 | 8s | GUI |
| Dev/Mod64/Compiler.cp | проверен | 0 / 0 / 0 | 0 | 0s | GUI |
| Dev/Mod64/HeapSpy.cp | проверен | 9 / 5 / 3 | 56 | 13s | GUI |
| Dev/Mod64/Profiler__Win.cp | заблокирован | `SIZE` записи в константе: раскладка записей CP не моделируется — SIZE of this type is not supported in a constant expression |  |  |  |
| Dev_dev/Mod/CCallVar.cp | проверен | 6 / 17 / 0 | 0 | 0s |  |
| Dev_dev/Mod/CFloat.cp | проверен | 0 / 0 / 0 | 8 | 0s |  |
| Dev_dev/Mod/Odc.cp | проверен | 172 / 33 / 42 | 28 | 138s | GUI |
| Dev_dev/Mod/OdcStdTest.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Dev_dev/Mod/OdcTest.cp | проверен | 17 / 3 / 4 | 10 | 97s | GUI |
| Dev_dev/Mod/OpenArr.cp | проверен | 32 / 0 / 0 | 22 | 28s |  |
| Dev_dev/Mod/ProfLin.cp | проверен | 22 / 5 / 20 | 9 | 18s |  |
| Dev_dev/Mod/ProfLinBench.cp | проверен | 10 / 0 / 10 | 1 | 39s |  |
| Dev_dev/Mod/ProfMap.cp | проверен | 5 / 0 / 3 | 0 | 12s |  |
| Dev_dev/Mod/PtrInit.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Dev_dev/Mod/PushInt.cp | проверен | 0 / 1 / 1 | 4 | 1s |  |
| Dev_dev/Mod/Select.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Dev_dev/Mod64/CFloatWin.cp | проверен | 0 / 0 / 0 | 5 | 0s |  |
| Dev_dev/Mod64/CFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Mod64/CFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Reject/TasksCtxCopy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksCtxVar.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksExclusiveCall.cp | проверен | 1 / 1 / 0 | 0 | 0s |  |
| Fbsd/Mod/Backends.cp | проверен | 77 / 28 / 20 | 17 | 226s | GUI |
| Fbsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 11s | GUI |
| Fbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Fbsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Fbsd/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 263s | GUI |
| Fbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Fbsd/Mod/Files.cp | проверен | 115 / 30 / 39 | 45 | 82s |  |
| Fbsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 21s | GUI |
| Fbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 3s |  |
| Fbsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Init.cp | проверен | 3 / 1 / 1 | 3 | 27s | GUI |
| Fbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 4s |  |
| Fbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Fbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Kernel.cp | проверен | 46 / 12 / 27 | 14 | 7s |  |
| Fbsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Fbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Mechanisms.cp | проверен | 163 / 25 / 237 | 5 | 191s | GUI |
| Fbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/PackedFiles.cp | проверен | 99 / 36 / 23 | 17 | 65s |  |
| Fbsd/Mod/Ports.cp | проверен | 163 / 39 / 53 | 10 | 268s | GUI |
| Fbsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 11s | GUI |
| Fbsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 6s |  |
| Fbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fig/Mod/Basic.cp | проверен | 499 / 66 / 28 | 42 | 200s | GUI |
| Fig/Mod/Cmds.cp | проверен | 71 / 3 / 11 | 16 | 31s | GUI |
| Fig/Mod/Models.cp | проверен | 182 / 29 / 48 | 77 | 223s | GUI |
| Fig/Mod/Points.cp | проверен | 69 / 6 / 2 | 21 | 10s | GUI |
| Fig/Mod/Views.cp | проверен | 649 / 38 / 149 | 60 | 154s | GUI |
| Form/Mod/Cmds.cp | проверен | 59 / 5 / 39 | 10 | 163s | GUI |
| Form/Mod/Controllers.cp | проверен | 74 / 22 / 52 | 61 | 58s | GUI |
| Form/Mod/Gen.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Form/Mod/Models.cp | проверен | 151 / 26 / 24 | 10 | 32s | GUI |
| Form/Mod/Views.cp | проверен | 62 / 7 / 11 | 27 | 12s | GUI |
| Gl3d/Mod/Audio.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/AudioSynth.cp | проверен | 7 / 5 / 0 | 9 | 5s |  |
| Gl3d/Mod/Bench.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Gl3d/Mod/City0.cp | проверен | 11 / 24 / 7 | 17 | 40s |  |
| Gl3d/Mod/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Glf.cp | проверен | 0 / 0 / 0 | 20 | 0s |  |
| Gl3d/Mod/Glx.cp | проверен | 0 / 23 / 11 | 1 | 2s |  |
| Gl3d/Mod/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/Sdl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Test.cp | проверен | 8 / 1 / 1 | 3 | 1s |  |
| Gl3d/Mod/Win.cp | проверен | 40 / 24 / 15 | 7 | 21s |  |
| Gl3d/ModActive/City0Gui.cp | проверен | 6 / 2 / 12 | 10 | 149s |  |
| Gl3d/ModActive/Sky.cp | проверен | 5 / 0 / 2 | 5 | 0s |  |
| Gl3d/ModActive/Traffic.cp | проверен | 57 / 41 / 38 | 45 | 179s |  |
| Gl3d/ModActive/TrafficGui.cp | проверен | 0 / 0 / 0 | 38 | 42s |  |
| Gl3d/ModWin/Audio.cp | проверен | 22 / 2 / 2 | 5 | 12s |  |
| Gl3d/ModWin/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/Glf.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Gl3d/ModWin/Glx.cp | проверен | 0 / 23 / 9 | 2 | 11s |  |
| Gl3d/ModWin/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/ModWin/Sdl.cp | проверен | 0 / 0 / 0 | 1 | 7s |  |
| Gl3d/ModWin/Win.cp | проверен | 36 / 4 / 17 | 3 | 32s |  |
| Gl3d_dev/Mod/Audio.cp | проверен | 3 / 1 / 0 | 18 | 0s |  |
| Gl3d_dev/ModActive/Traffic.cp | проверен | 30 / 1 / 54 | 0 | 123s |  |
| Gl3d_dev/ModWin/Win.cp | заблокирован | процедура импорта `Win.Scancode` отброшена в заглушке (тип параметра) |  |  |  |
| Iface/Mod/Ifaces.cp | проверен | 15 / 1 / 9 | 0 | 9s |  |
| Json/Mod/Api.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Json/Mod/Base.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Json/Mod/Bench.cp | проверен | 9 / 1 / 5 | 3 | 2s |  |
| Json/Mod/Dom.cp | проверен | 40 / 6 / 118 | 17 | 114s |  |
| Json/Mod/Examples.cp | проверен | 23 / 2 / 10 | 8 | 40s |  |
| Json/Mod/Native.cp | проверен | 30 / 17 / 11 | 13 | 73s |  |
| Json/Mod/Test.cp | проверен | 9 / 1 / 5 | 3 | 1s |  |
| Json/Mod/TestDispatch.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Json/Mod/Write.cp | проверен | 92 / 25 / 8 | 24 | 6s |  |
| Kprobe_dev/Mod/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/B.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Db.cp | проверен | 152 / 182 / 24 | 16 | 72s |  |
| Kv/ModActive/Fault.cp | проверен | 210 / 40 / 6 | 0 | 44s |  |
| Kv/ModActive/Lin.cp | проверен | 12 / 5 / 3 | 2 | 1s |  |
| Kv/ModActive/Pages.cp | проверен | 204 / 35 / 10 | 0 | 174s |  |
| Kv/ModActive/Store.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Tree.cp | проверен | 177 / 44 / 319 | 25 | 131s |  |
| Kv_dev/Mod/Basic.cp | проверен | 55 / 4 / 44 | 6 | 8s |  |
| Kv_dev/Mod/Bench.cp | проверен | 59 / 4 / 34 | 0 | 16s |  |
| Kv_dev/Mod/Crash.cp | проверен | 22 / 1 / 24 | 2 | 23s |  |
| Kv_dev/Mod/Model.cp | проверен | 79 / 20 / 24 | 3 | 38s |  |
| Kv_dev/Mod/Tasks.cp | проверен | 41 / 7 / 36 | 6 | 12s |  |
| Kv_dev/Mod/Tree.cp | проверен | 89 / 2 / 94 | 2 | 128s |  |
| Lin/Mod/Backends.cp | проверен | 78 / 22 / 19 | 14 | 151s | GUI |
| Lin/Mod/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 9 | 1s | GUI |
| Lin/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 1s |  |
| Lin/Mod/Dates.cp | проверен | 11 / 0 / 8 | 2 | 1s |  |
| Lin/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 244s | GUI |
| Lin/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Lin/Mod/Fenv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/FileDrops.cp | проверен | 2 / 1 / 0 | 2 | 0s | GUI |
| Lin/Mod/Files.cp | проверен | 116 / 30 / 42 | 45 | 80s |  |
| Lin/Mod/Files64.cp | проверен | 88 / 23 / 39 | 44 | 55s |  |
| Lin/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 19s | GUI |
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
| Lin/Mod/Gui.cp | проверен | 30 / 4 / 7 | 3 | 5s |  |
| Lin/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Init.cp | проверен | 3 / 1 / 1 | 3 | 20s | GUI |
| Lin/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 6s |  |
| Lin/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Lin/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Kernel.cp | проверен | 54 / 12 / 37 | 15 | 9s |  |
| Lin/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Lin/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Mechanisms.cp | проверен | 140 / 21 / 264 | 5 | 201s | GUI |
| Lin/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/PackedFiles.cp | проверен | 99 / 36 / 23 | 17 | 67s |  |
| Lin/Mod/Ports.cp | проверен | 78 / 11 / 11 | 22 | 92s | GUI |
| Lin/Mod/PrintPorts.cp | проверен | 79 / 20 / 14 | 8 | 37s | GUI |
| Lin/Mod/Printers.cp | проверен | 22 / 3 / 47 | 12 | 245s | GUI |
| Lin/Mod/RastersPng.cp | проверен | 45 / 7 / 12 | 5 | 10s | GUI |
| Lin/Mod/Registry.cp | проверен | 4 / 1 / 1 | 13 | 6s |  |
| Lin/Mod/Rt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Backends.cp | проверен | 78 / 22 / 19 | 14 | 146s | GUI |
| Lin/Mod64/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Files.cp | проверен | 114 / 31 / 40 | 47 | 81s |  |
| Lin/Mod64/Files64.cp | проверен | 88 / 27 / 35 | 44 | 75s |  |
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
| Lin/Mod64/Kernel.cp | проверен | 63 / 14 / 36 | 17 | 10s |  |
| Lin/Mod64/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64Active/Kernel.cp | проверен | 66 / 30 / 43 | 24 | 16s |  |
| Lin/Mod64Active/Os.cp | проверен | 18 / 0 / 13 | 22 | 2s |  |
| Lin/ModActive/Console.cp | проверен | 59 / 29 / 6 | 12 | 13s |  |
| Lin/ModActive/Init.cp | проверен | 3 / 1 / 1 | 3 | 22s | GUI |
| Lin/ModActive/Kernel.cp | проверен | 57 / 28 / 44 | 22 | 16s |  |
| Lin/ModActive/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/ModActive/Os.cp | проверен | 18 / 0 / 13 | 22 | 2s |  |
| Lin/ModActive/Pace.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/ModActive/Threads.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin_dev/Mod/Files.cp | проверен | 36 / 2 / 6 | 9 | 4s |  |
| Lin_dev/Mod/ForeignNew.cp | проверен | 11 / 0 / 0 | 3 | 0s |  |
| Lin_dev/Mod/TrapChain.cp | проверен | 0 / 12 / 0 | 1 | 2s |  |
| Lin_dev/Mod/WaylandProbe.cp | проверен | 0 / 0 / 1 | 4 | 1s | GUI |
| Mdi/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 6s |  |
| Mdi/Mod/Init.cp | проверен | 0 / 0 / 0 | 2 | 11s |  |
| Mdi/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Mdi/Mod/Menus.cp | проверен | 3 / 8 / 21 | 58 | 200s | GUI |
| Mdi/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 16s | GUI |
| Mdi/Mod64/Config.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Mdi/Mod64/Init.cp | проверен | 0 / 0 / 0 | 2 | 11s |  |
| Mdi/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 2s |  |
| Mdi/Mod64/Menus.cp | проверен | 5 / 9 / 34 | 56 | 267s | GUI |
| Mdi/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 21s | GUI |
| Nbsd/Mod/Backends.cp | проверен | 77 / 28 / 20 | 17 | 198s | GUI |
| Nbsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 10s | GUI |
| Nbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Nbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Nbsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Nbsd/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 304s | GUI |
| Nbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Nbsd/Mod/Files.cp | проверен | 115 / 31 / 38 | 45 | 99s |  |
| Nbsd/Mod/Files64.cp | проверен | 81 / 21 / 28 | 44 | 45s |  |
| Nbsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 22s | GUI |
| Nbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 3s |  |
| Nbsd/Mod/Init.cp | проверен | 3 / 1 / 1 | 3 | 26s | GUI |
| Nbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 4s |  |
| Nbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Nbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Kernel.cp | проверен | 44 / 12 / 29 | 14 | 7s |  |
| Nbsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Nbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Mechanisms.cp | проверен | 163 / 25 / 237 | 5 | 194s | GUI |
| Nbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/PackedFiles.cp | проверен | 99 / 36 / 23 | 17 | 72s |  |
| Nbsd/Mod/Ports.cp | проверен | 163 / 39 / 53 | 10 | 274s | GUI |
| Nbsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 13s | GUI |
| Nbsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 6s |  |
| Nbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Backends.cp | проверен | 77 / 28 / 20 | 17 | 194s | GUI |
| Obsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 11s | GUI |
| Obsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Obsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Obsd/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 299s | GUI |
| Obsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Obsd/Mod/Files.cp | проверен | 115 / 30 / 39 | 45 | 85s |  |
| Obsd/Mod/Files64.cp | проверен | 81 / 20 / 29 | 44 | 43s |  |
| Obsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 22s | GUI |
| Obsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 3s |  |
| Obsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Init.cp | проверен | 3 / 1 / 1 | 3 | 26s | GUI |
| Obsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 4s |  |
| Obsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Kernel.cp | проверен | 44 / 12 / 29 | 15 | 7s |  |
| Obsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 0s |  |
| Obsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Mechanisms.cp | проверен | 163 / 25 / 237 | 5 | 189s | GUI |
| Obsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/PackedFiles.cp | проверен | 99 / 36 / 23 | 17 | 68s |  |
| Obsd/Mod/Ports.cp | проверен | 163 / 39 / 53 | 10 | 274s | GUI |
| Obsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 12s | GUI |
| Obsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 6s |  |
| Obsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obx/Mod/Actions.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Address0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Address1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Address2.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ascii.cp | проверен | 43 / 12 / 7 | 3 | 14s | GUI |
| Obx/Mod/BlackBox.cp | проверен | 325 / 23 / 7 | 39 | 36s | GUI |
| Obx/Mod/Buttons.cp | проверен | 533 / 11 / 380 | 0 | 296s | GUI |
| Obx/Mod/Calc.cp | проверен | 105 / 22 / 1243 | 27 | 186s | GUI |
| Obx/Mod/Caps.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Cas0.cp | проверен | 20 / 4 / 12 | 0 | 1s |  |
| Obx/Mod/Cas1.cp | проверен | 7 / 1 / 1 | 3 | 1s |  |
| Obx/Mod/Cas2.cp | проверен | 14 / 5 / 18 | 0 | 2s |  |
| Obx/Mod/Comparables.cp | проверен | 0 / 0 / 20 | 0 | 1s |  |
| Obx/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ContIter.cp | проверен | 5 / 0 / 1 | 0 | 0s | GUI |
| Obx/Mod/ControlShifter.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Controls.cp | проверен | 76 / 3 / 0 | 1 | 5s | GUI |
| Obx/Mod/Conv.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Count0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Count1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ctrls.cp | проверен | 65 / 7 / 298 | 36 | 189s | GUI |
| Obx/Mod/Cubes.cp | проверен | 363 / 3 / 4 | 1 | 99s | GUI |
| Obx/Mod/Db.cp | проверен | 7 / 0 / 1 | 2 | 1s | GUI |
| Obx/Mod/Dialog.cp | проверен | 4 / 8 / 9 | 0 | 15s |  |
| Obx/Mod/Fact.cp | проверен | 13 / 1 / 14 | 1 | 5s | GUI |
| Obx/Mod/FileTree.cp | проверен | 5 / 2 / 33 | 2 | 36s | GUI |
| Obx/Mod/FldCtrls.cp | проверен | 1618 / 31 / 14 | 2 | 248s | GUI |
| Obx/Mod/Graphs.cp | проверен | 199 / 5 / 15 | 27 | 31s | GUI |
| Obx/Mod/Hello0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Hello1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/LabelLister.cp | проверен | 4 / 0 / 3 | 0 | 2s | GUI |
| Obx/Mod/Lines.cp | проверен | 81 / 12 / 4 | 25 | 30s | GUI |
| Obx/Mod/Links.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Lookup0.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/Lookup1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/MMerge.cp | проверен | 0 / 0 / 0 | 6 | 23s | GUI |
| Obx/Mod/Omosi.cp | проверен | 150 / 35 / 56 | 47 | 135s | GUI |
| Obx/Mod/Open0.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Open1.cp | проверен | 0 / 0 / 0 | 3 | 1s | GUI |
| Obx/Mod/Orders.cp | проверен | 48 / 14 / 5 | 5 | 59s | GUI |
| Obx/Mod/PDBRep0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep1.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/PDBRep2.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/PDBRep3.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/PDBRep4.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ParCmd.cp | проверен | 0 / 0 / 0 | 3 | 1s | GUI |
| Obx/Mod/Patterns.cp | проверен | 125 / 1 / 8 | 0 | 4s | GUI |
| Obx/Mod/PhoneDB.cp | проверен | 12 / 1 / 0 | 0 | 0s |  |
| Obx/Mod/PhoneUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/PhoneUI1.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Pi.cp | проверен | 2 / 0 / 6 | 0 | 1s |  |
| Obx/Mod/Points.cp | проверен | 219 / 26 / 15 | 0 | 6s |  |
| Obx/Mod/Printables.cp | проверен | 0 / 0 / 8 | 0 | 0s |  |
| Obx/Mod/Random.cp | проверен | 3 / 1 / 0 | 0 | 1s |  |
| Obx/Mod/RatCalc.cp | проверен | 58 / 3 / 38 | 12 | 126s | GUI |
| Obx/Mod/Sample.cp | проверен | 3 / 3 / 0 | 0 | 0s |  |
| Obx/Mod/Scroll.cp | проверен | 1661 / 9 / 54 | 0 | 103s | GUI |
| Obx/Mod/Stores.cp | проверен | 55 / 4 / 17 | 0 | 8s |  |
| Obx/Mod/Sun.cp | проверен | 65 / 30 / 0 | 6 | 3s |  |
| Obx/Mod/TabViews.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Obx/Mod/Tabs.cp | проверен | 3 / 2 / 6 | 1 | 2s | GUI |
| Obx/Mod/Tickers.cp | проверен | 203 / 7 / 37 | 0 | 33s | GUI |
| Obx/Mod/Trap.cp | проверен | 0 / 0 / 2 | 0 | 0s | GUI |
| Obx/Mod/Twins.cp | проверен | 861 / 62 / 56 | 0 | 76s | GUI |
| Obx/Mod/UnitConv.cp | проверен | 0 / 3 / 0 | 0 | 1s | GUI |
| Obx/Mod/Views0.cp | проверен | 0 / 1 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views1.cp | проверен | 44 / 1 / 0 | 0 | 1s | GUI |
| Obx/Mod/Views10.cp | проверен | 284 / 4 / 0 | 0 | 8s | GUI |
| Obx/Mod/Views11.cp | проверен | 294 / 5 / 0 | 0 | 9s | GUI |
| Obx/Mod/Views12.cp | проверен | 321 / 8 / 1 | 0 | 11s | GUI |
| Obx/Mod/Views13.cp | проверен | 86 / 10 / 1 | 23 | 3s | GUI |
| Obx/Mod/Views14.cp | проверен | 176 / 12 / 2 | 3 | 8s | GUI |
| Obx/Mod/Views2.cp | проверен | 154 / 1 / 0 | 0 | 3s | GUI |
| Obx/Mod/Views3.cp | проверен | 176 / 1 / 0 | 0 | 3s | GUI |
| Obx/Mod/Views4.cp | проверен | 253 / 1 / 0 | 0 | 6s | GUI |
| Obx/Mod/Views5.cp | проверен | 960 / 6 / 24 | 0 | 88s | GUI |
| Obx/Mod/Views6.cp | проверен | 1126 / 6 / 25 | 0 | 114s | GUI |
| Obx/Mod/Visitor.cp | проверен | 20 / 11 / 0 | 0 | 2s |  |
| Obx/Mod/Wrappers.cp | проверен | 94 / 3 / 0 | 1 | 10s | GUI |
| Obx/Mod64Active/Actor12.cp | проверен | 13 / 5 / 5 | 0 | 2s |  |
| Obx/Mod64Active/Actor13.cp | проверен | 35 / 1 / 4 | 0 | 1s |  |
| Obx/Mod64Active/Actor14.cp | проверен | 146 / 11 / 5 | 0 | 4s |  |
| Obx/Mod64Active/Actor15.cp | проверен | 54 / 9 / 46 | 27 | 11s |  |
| Obx/Mod64Active/Actor16.cp | проверен | 2731 / 646 / 78 | 0 | 1173s |  |
| Obx/Mod64Active/Ants.cp | проверен | 17 / 6 / 383 | 54 | 173s |  |
| Obx/Mod64Active/AntsNode.cp | проверен | 50 / 17 / 32 | 20 | 127s |  |
| Obx/Mod64Active/AntsView.cp | проверен | 133 / 18 / 22 | 14 | 595s | GUI |
| Obx/Mod64Active/Bank0.cp | проверен | 8 / 0 / 7 | 0 | 1s |  |
| Obx/Mod64Active/Bank1.cp | проверен | 39 / 11 / 3 | 0 | 3s |  |
| Obx/Mod64Active/Bank2.cp | проверен | 43 / 7 / 18 | 0 | 2s |  |
| Obx/Mod64Active/Bank3.cp | проверен | 30 / 4 / 3 | 0 | 0s |  |
| Obx/Mod64Active/Bank4.cp | проверен | 6 / 0 / 0 | 5 | 0s |  |
| Obx/Mod64Active/Bank5.cp | проверен | 54 / 2 / 15 | 0 | 7s |  |
| Obx/Mod64Active/Bank6.cp | проверен | 19 / 0 / 12 | 0 | 3s |  |
| Obx/Mod64Active/BankCtx.cp | проверен | 89 / 4 / 6 | 0 | 3s |  |
| Obx/Mod64Active/BufCtx.cp | проверен | 315 / 7 / 28 | 0 | 18s |  |
| Obx/Mod64Active/Chan0.cp | проверен | 14 / 2 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Chan1.cp | проверен | 20 / 2 / 6 | 0 | 2s |  |
| Obx/Mod64Active/Chan2.cp | проверен | 5 / 2 / 8 | 0 | 1s |  |
| Obx/Mod64Active/City.cp | проверен | 1 / 11 / 676 | 255 | 188s |  |
| Obx/Mod64Active/CityMap.cp | проверен | 105 / 58 / 188 | 2 | 157s |  |
| Obx/Mod64Active/CityView.cp | проверен | 160 / 5 / 17 | 4 | 113s | GUI |
| Obx/Mod64Active/Computon.cp | проверен | 11 / 1 / 3 | 0 | 1s |  |
| Obx/Mod64Active/DownChan.cp | проверен | 50 / 0 / 9 | 0 | 2s |  |
| Obx/Mod64Active/DownCtx.cp | проверен | 92 / 1 / 9 | 0 | 3s |  |
| Obx/Mod64Active/Event0.cp | проверен | 37 / 2 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Event1.cp | проверен | 92 / 17 / 14 | 0 | 9s |  |
| Obx/Mod64Active/Event2.cp | проверен | 44 / 5 / 12 | 0 | 4s |  |
| Obx/Mod64Active/Event3.cp | проверен | 53 / 4 / 6 | 0 | 5s |  |
| Obx/Mod64Active/Event4.cp | проверен | 29 / 1 / 5 | 0 | 2s |  |
| Obx/Mod64Active/Event5.cp | проверен | 112 / 26 / 13 | 1 | 33s |  |
| Obx/Mod64Active/File.cp | проверен | 6 / 3 / 0 | 4 | 1s |  |
| Obx/Mod64Active/Kv0.cp | проверен | 0 / 1 / 2 | 2 | 0s |  |
| Obx/Mod64Active/Kv1.cp | проверен | 37 / 10 / 30 | 2 | 43s |  |
| Obx/Mod64Active/Kv2.cp | проверен | 0 / 0 / 3 | 4 | 0s |  |
| Obx/Mod64Active/Life.cp | проверен | 96 / 49 / 7 | 56 | 143s |  |
| Obx/Mod64Active/LifeView.cp | проверен | 130 / 0 / 11 | 4 | 51s | GUI |
| Obx/Mod64Active/Once.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Obx/Mod64Active/PipeCtx.cp | проверен | 54 / 2 / 13 | 0 | 4s |  |
| Obx/Mod64Active/Proto0.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Restart.cp | проверен | 8 / 1 / 5 | 1 | 1s |  |
| Obx/Mod64Active/Select0.cp | проверен | 11 / 0 / 5 | 0 | 0s |  |
| Obx/Mod64Active/Stm0.cp | проверен | 5 / 0 / 0 | 3 | 1s |  |
| Obx/Mod64Active/Stm1.cp | проверен | 0 / 0 / 2 | 3 | 0s |  |
| Obx/Mod64Active/Stm2.cp | проверен | 4 / 0 / 2 | 4 | 0s |  |
| Obx/Mod64Active/Tasks0.cp | проверен | 3 / 1 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks1.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks2.cp | проверен | 120 / 7 / 6 | 0 | 3s |  |
| Obx/Mod64Active/Tasks3.cp | проверен | 15 / 0 / 3 | 0 | 0s |  |
| Obx/Mod64Active/Tasks4.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod64Active/Traffic.cp | проверен | 47 / 44 / 755 | 92 | 256s |  |
| Obx/Mod64Active/TrafficBld.cp | проверен | 20 / 14 / 0 | 1 | 15s |  |
| Obx/Mod64Active/TrafficBus.cp | проверен | 20 / 18 / 0 | 3 | 1s |  |
| Obx/Mod64Active/TrafficCity.cp | проверен | 60 / 43 / 107 | 28 | 125s |  |
| Obx/Mod64Active/TrafficDem.cp | проверен | 35 / 16 / 33 | 1 | 19s |  |
| Obx/Mod64Active/TrafficLc.cp | проверен | 16 / 17 / 0 | 1 | 16s |  |
| Obx/Mod64Active/TrafficMap.cp | проверен | 130 / 35 / 406 | 4 | 87s |  |
| Obx/Mod64Active/TrafficPed.cp | проверен | 134 / 123 / 22 | 6 | 159s |  |
| Obx/Mod64Active/TrafficView.cp | проверен | 171 / 19 / 10 | 2 | 127s | GUI |
| Obx/Mod64Active/WebApp.cp | проверен | 52 / 8 / 53 | 0 | 13s |  |
| Obx/Mod64Active/WebElm.cp | проверен | 339 / 8 / 9 | 1 | 10s |  |
| Obx/Mod64Active/WebForm.cp | проверен | 51 / 0 / 3 | 0 | 3s |  |
| Obx/Mod64Active/WebFormWin.cp | проверен | 52 / 17 / 9 | 13 | 67s | GUI |
| Obx/Mod64Active/WebMulti.cp | проверен | 109 / 6 / 5 | 1 | 25s |  |
| Obx/Mod64Active/Work0.cp | проверен | 0 / 0 / 2 | 1 | 0s |  |
| Obx_dev/Mod/Ifaces.cp | проверен | 35 / 28 / 3 | 0 | 2s |  |
| Obx_dev/Mod/IfacesUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Obx_dev/Mod/Sun.cp | проверен | 0 / 2 / 0 | 11 | 0s |  |
| Obx_dev/Mod/Visitor.cp | проверен | 27 / 14 / 1 | 0 | 1s |  |
| Obx_dev/Mod64/Ants.cp | проверен | 77 / 9 / 25 | 21 | 306s |  |
| Obx_dev/Mod64/AntsGui.cp | проверен | 3 / 0 / 1 | 7 | 1s |  |
| Obx_dev/Mod64/City.cp | проверен | 1 / 8 / 18 | 22 | 93s |  |
| Obx_dev/Mod64/CityFile.cp | проверен | 0 / 0 / 5 | 0 | 1s |  |
| Obx_dev/Mod64/CityGui.cp | проверен | 0 / 0 / 3 | 3 | 1s |  |
| Obx_dev/Mod64/CityMap.cp | проверен | 42 / 27 / 82 | 16 | 223s |  |
| Obx_dev/Mod64/CitySnap.cp | проверен | 32 / 29 / 12 | 8 | 299s |  |
| Obx_dev/Mod64/Events.cp | проверен | 9 / 0 / 0 | 0 | 0s |  |
| Obx_dev/Mod64/Life.cp | проверен | 38 / 5 / 49 | 8 | 125s |  |
| Obx_dev/Mod64/LifeFile.cp | проверен | 3 / 0 / 3 | 0 | 1s |  |
| Obx_dev/Mod64/LifeGui.cp | проверен | 0 / 0 / 1 | 2 | 0s |  |
| Obx_dev/Mod64/LifeNet.cp | проверен | 6 / 3 / 0 | 9 | 38s |  |
| Obx_dev/Mod64/LifeSnap.cp | проверен | 3 / 2 / 0 | 4 | 38s |  |
| Obx_dev/Mod64/Traffic.cp | проверен | 84 / 2 / 147 | 39 | 275s |  |
| Obx_dev/Mod64/TrafficCity.cp | проверен | 10 / 2 / 20 | 6 | 45s |  |
| Obx_dev/Mod64/TrafficCityFile.cp | проверен | 0 / 0 / 6 | 0 | 0s |  |
| Obx_dev/Mod64/TrafficGui.cp | проверен | 0 / 0 / 1 | 2 | 0s |  |
| Obx_dev/Mod64/TrafficTransit.cp | проверен | 54 / 21 / 108 | 19 | 177s |  |
| Obx_dev/Mod64/WebApp.cp | проверен | 11 / 5 / 19 | 3 | 31s |  |
| Obx_dev/Mod64/WebElm.cp | проверен | 45 / 8 / 39 | 3 | 116s |  |
| Obx_dev/Mod64/WebForm.cp | проверен | 45 / 8 / 39 | 5 | 127s |  |
| Obx_dev/Mod64/WebFormWin.cp | проверен | 23 / 1 / 24 | 0 | 7s | GUI |
| Obx_dev/Mod64/WebMulti.cp | проверен | 45 / 8 / 39 | 5 | 128s |  |
| Ole/Mod/Client.cp | проверен | 11 / 6 / 86 | 133 | 317s | GUI |
| Ole/Mod/Data.cp | проверен | 82 / 7 / 8 | 31 | 208s | GUI |
| Ole/Mod/Server.cp | проверен | 22 / 1 / 1 | 114 | 171s | GUI |
| Ole/Mod/Storage.cp | проверен | 110 / 16 / 21 | 11 | 30s | GUI |
| Ole/Mod/Views.cp | проверен | 0 / 1 / 0 | 4 | 37s | GUI |
| Ole/Mod/Windows.cp | проверен | 1 / 4 / 0 | 0 | 12s | GUI |
| Paket/Mod/Controller.cp | проверен | 2 / 0 / 3 | 2 | 2s | GUI |
| Paket/Mod/Decode.cp | проверен | 2 / 0 / 1 | 2 | 2s | GUI |
| Paket/Mod/Feed.cp | проверен | 4 / 0 / 2 | 0 | 1s |  |
| Paket/Mod/Files.cp | проверен | 6 / 1 / 4 | 3 | 6s | GUI |
| Paket/Mod/Http.cp | проверен | 117 / 8 / 5 | 7 | 51s | GUI |
| Paket/Mod/Model.cp | проверен | 9 / 5 / 2 | 1 | 1s |  |
| Paket/Mod/Reader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Paket/Mod/View.cp | проверен | 6 / 1 / 1 | 3 | 31s | GUI |
| Raft/ModActive/Core.cp | проверен | 231 / 54 / 311 | 31 | 143s |  |
| Raft/ModActive/KvStorage.cp | проверен | 73 / 23 / 214 | 2 | 45s |  |
| Raft/ModActive/Sm.cp | проверен | 32 / 14 / 4 | 5 | 2s |  |
| Raft/ModActive/Storage.cp | проверен | 67 / 11 / 3 | 0 | 6s |  |
| Raft/ModActive/VLog.cp | проверен | 159 / 37 / 5 | 7 | 19s |  |
| Raft/ModActive/VMembers.cp | проверен | 200 / 39 / 192 | 20 | 167s |  |
| Raft/ModActive/VNode.cp | проверен | 247 / 35 / 69 | 32 | 165s |  |
| Raft/ModActive/VNodeTcp.cp | проверен | 184 / 29 / 64 | 40 | 88s |  |
| Raft/ModActive/VStore.cp | проверен | 562 / 22 / 20 | 0 | 53s |  |
| Raft_dev/Mod/Bench.cp | проверен | 21 / 5 / 6 | 7 | 48s |  |
| Raft_dev/Mod/Sim.cp | проверен | 208 / 27 / 133 | 117 | 175s |  |
| Raft_dev/Mod/VMembers.cp | проверен | 36 / 2 / 191 | 7 | 128s |  |
| Raft_dev/Mod/VNet.cp | проверен | 16 / 12 / 1 | 12 | 16s |  |
| Raft_dev/Mod/VNode.cp | проверен | 469 / 15 / 5 | 24 | 133s |  |
| Raft_dev/Mod/VNodeTcp.cp | проверен | 71 / 22 / 12 | 105 | 102s |  |
| Raft_dev/Mod/VPort.cp | проверен | 397 / 23 / 9 | 19 | 131s |  |
| Raft_dev/Mod/VSim.cp | проверен | 601 / 25 / 34 | 42 | 640s |  |
| Robust/Mod64Active/Parallel.cp | проверен | 6 / 3 / 2 | 0 | 1s |  |
| Robust_dev/Mod64/Client.cp | проверен | 38 / 4 / 5 | 0 | 3s |  |
| Robust_dev/Mod64/Parallel.cp | проверен | 10 / 0 / 10 | 0 | 3s |  |
| Sql/Mod/Browser.cp | проверен | 1 / 1 / 0 | 4 | 1s | GUI |
| Sql/Mod/Controls.cp | проверен | 158 / 15 / 344 | 162 | 143s | GUI |
| Sql/Mod/DB.cp | проверен | 106 / 35 / 40 | 119 | 162s |  |
| Sql/Mod/Drivers.cp | проверен | 32 / 6 / 5 | 0 | 6s |  |
| Sql/Mod/ObxDB.cp | проверен | 42 / 10 / 19 | 0 | 6s |  |
| Sql/Mod/ObxExt.cp | проверен | 1 / 4 / 12 | 0 | 1s |  |
| Sql/Mod/ObxGen.cp | проверен | 54 / 9 / 20 | 0 | 40s | GUI |
| Sql/Mod/ObxInit.cp | проверен | 42 / 0 / 0 | 0 | 0s |  |
| Sql/Mod/ObxNets.cp | проверен | 22 / 3 / 22 | 1 | 24s |  |
| Sql/Mod/ObxTab.cp | проверен | 15 / 0 / 3 | 2 | 5s | GUI |
| Sql/Mod/ObxUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Sql/Mod/ObxViews.cp | проверен | 131 / 20 / 23 | 28 | 73s | GUI |
| Std/Mod/Api.cp | проверен | 57 / 8 / 101 | 5 | 135s | GUI |
| Std/Mod/CFrames.cp | проверен | 19 / 8 / 0 | 0 | 2s | GUI |
| Std/Mod/Clocks.cp | проверен | 64 / 3 / 40 | 2 | 24s | GUI |
| Std/Mod/Cmds.cp | проверен | 152 / 28 / 116 | 44 | 248s | GUI |
| Std/Mod/Coder.cp | проверен | 16 / 3 / 12 | 37 | 110s | GUI |
| Std/Mod/ColorDialog.cp | проверен | 45 / 19 / 0 | 25 | 54s | GUI |
| Std/Mod/Config.cp | проверен | 5 / 0 / 3 | 2 | 13s | GUI |
| Std/Mod/Debug.cp | проверен | 13 / 3 / 16 | 17 | 39s | GUI |
| Std/Mod/Dialog.cp | проверен | 126 / 29 / 71 | 7 | 182s | GUI |
| Std/Mod/Documents.cp | проверен | 216 / 40 / 1224 | 212 | 210s | GUI |
| Std/Mod/FilesBrowser.cp | проверен | 153 / 17 / 109 | 142 | 177s | GUI |
| Std/Mod/Folds.cp | проверен | 11 / 6 / 17 | 88 | 109s | GUI |
| Std/Mod/Grids.cp | проверен | 63 / 23 / 418 | 268 | 476s | GUI |
| Std/Mod/Headers.cp | проверен | 229 / 12 / 12 | 23 | 108s | GUI |
| Std/Mod/Inflate.cp | проверен | 256 / 14 / 12 | 15 | 19s |  |
| Std/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Std/Mod/Links.cp | проверен | 58 / 14 / 190 | 121 | 206s | GUI |
| Std/Mod/Loader.cp | проверен | 51 / 6 / 18 | 12 | 59s |  |
| Std/Mod/Log.cp | проверен | 2 / 2 / 22 | 28 | 30s | GUI |
| Std/Mod/MenuTool.cp | проверен | 7 / 2 / 7 | 9 | 40s | GUI |
| Std/Mod/Menus.cp | проверен | 40 / 16 / 16 | 173 | 153s | GUI |
| Std/Mod/Pictures.cp | проверен | 295 / 8 / 2 | 5 | 34s | GUI |
| Std/Mod/Rasters.cp | проверен | 193 / 49 / 40 | 16 | 296s | GUI |
| Std/Mod/RastersPng.cp | проверен | 98 / 15 / 8 | 5 | 77s | GUI |
| Std/Mod/Registry.cp | проверен | 8 / 0 / 0 | 0 | 0s |  |
| Std/Mod/Scrollbars.cp | проверен | 177 / 51 / 275 | 47 | 137s | GUI |
| Std/Mod/Scrollers.cp | проверен | 760 / 84 / 82 | 49 | 213s | GUI |
| Std/Mod/Stamps.cp | проверен | 37 / 8 / 44 | 61 | 105s | GUI |
| Std/Mod/StdCFrames.cp | проверен | 278 / 30 / 801 | 34002 | 886s | GUI |
| Std/Mod/TabFrames.cp | проверен | 333 / 61 / 82 | 57 | 191s | GUI |
| Std/Mod/TabViews.cp | проверен | 138 / 15 / 3 | 81 | 138s | GUI |
| Std/Mod/Tables.cp | проверен | 190 / 27 / 464 | 87 | 229s | GUI |
| Std/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 11 | 5s | GUI |
| Std/Mod/Tiles.cp | проверен | 3 / 3 / 3 | 130 | 90s | GUI |
| Std/Mod/ViewSizer.cp | проверен | 1 / 5 / 2 | 6 | 3s | GUI |
| Std/Mod/Windows.cp | проверен | 245 / 7 / 43 | 368 | 459s | GUI |
| Std/Mod64/Loader.cp | проверен | 51 / 6 / 18 | 12 | 42s |  |
| System/Mod/Console.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| System/Mod/Containers.cp | проверен | 347 / 33 / 20 | 88 | 144s | GUI |
| System/Mod/Controllers.cp | проверен | 67 / 1 / 34 | 42 | 16s | GUI |
| System/Mod/Controls.cp | проверен | 58 / 12 / 86 | 104214 | 165s | GUI |
| System/Mod/Converters.cp | проверен | 17 / 1 / 5 | 1 | 4s |  |
| System/Mod/Dates.cp | проверен | 42 / 27 / 0 | 0 | 1s |  |
| System/Mod/Dialog.cp | проверен | 11 / 6 / 10 | 155 | 87s | GUI |
| System/Mod/Documents.cp | проверен | 129 / 22 / 2691 | 102 | 249s | GUI |
| System/Mod/Files.cp | проверен | 4 / 1 / 0 | 0 | 0s |  |
| System/Mod/Files64.cp | проверен | 4 / 1 / 0 | 0 | 0s |  |
| System/Mod/Fonts.cp | проверен | 6 / 1 / 0 | 0 | 0s |  |
| System/Mod/In.cp | проверен | 2 / 1 / 0 | 3 | 1s | GUI |
| System/Mod/Int64.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| System/Mod/Integers.cp | проверен | 37 / 41 / 174 | 33 | 196s |  |
| System/Mod/Kernel.cp | проверен | 179 / 18 / 39 | 120 | 78s |  |
| System/Mod/Librarian.cp | проверен | 5 / 5 / 2 | 2 | 3s |  |
| System/Mod/Log.cp | проверен | 18 / 0 / 0 | 1 | 0s |  |
| System/Mod/Loop.cp | проверен | 2 / 1 / 8 | 0 | 8s |  |
| System/Mod/Math.cp | проверен | 13 / 0 / 1 | 9 | 1s |  |
| System/Mod/Mechanisms.cp | проверен | 0 / 5 / 0 | 3 | 0s | GUI |
| System/Mod/Meta.cp | проверен | 30 / 13 / 23 | 136 | 13s |  |
| System/Mod/Models.cp | проверен | 78 / 0 / 32 | 2 | 5s | GUI |
| System/Mod/Ports.cp | проверен | 153 / 94 / 31 | 1 | 6s | GUI |
| System/Mod/Printers.cp | проверен | 13 / 0 / 0 | 0 | 0s | GUI |
| System/Mod/Printing.cp | проверен | 17 / 3 / 13 | 6 | 16s | GUI |
| System/Mod/Properties.cp | проверен | 49 / 9 / 1 | 6 | 6s | GUI |
| System/Mod/SMath.cp | проверен | 13 / 0 / 1 | 7 | 1s |  |
| System/Mod/Sequencers.cp | проверен | 11 / 1 / 3 | 0 | 1s |  |
| System/Mod/Services.cp | проверен | 918 / 11 / 1541 | 58 | 384s |  |
| System/Mod/Stores.cp | проверен | 77 / 11 / 298 | 28 | 90s |  |
| System/Mod/Stores64.cp | проверен | 20 / 30 / 12 | 31 | 6s |  |
| System/Mod/Strings.cp | проверен | 248 / 31 / 368 | 6 | 171s |  |
| System/Mod/Utf.cp | проверен | 35 / 1 / 1 | 1 | 2s |  |
| System/Mod/Views.cp | проверен | 184 / 27 / 48 | 120 | 107s | GUI |
| System/Mod/Windows.cp | проверен | 536 / 58 / 164 | 240 | 188s | GUI |
| System/Mod64/Int64.cp | проверен | 0 / 1 / 0 | 0 | 1s |  |
| System/Mod64/Kernel.cp | проверен | 150 / 19 / 34 | 128 | 72s |  |
| System/Mod64/Kernel64.cp | проверен | 0 / 1 / 0 | 5 | 2s |  |
| System/Mod64/Math.cp | проверен | 15 / 1 / 1 | 9 | 1s |  |
| System/Mod64/Stores64.cp | проверен | 20 / 30 / 12 | 31 | 6s |  |
| System/Mod64Active/Kernel.cp | проверен | 220 / 30 / 48 | 159 | 100s |  |
| System/Mod64Active/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Kernel.cp | проверен | 243 / 30 / 52 | 154 | 107s |  |
| System/ModActive/Os.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Poller.cp | проверен | 2 / 0 / 0 | 2 | 0s |  |
| System/ModActive/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Tasks.cp | проверен | 43 / 24 / 9 | 124 | 83s | GUI |
| System_dev/Mod/ActionTrap.cp | проверен | 3 / 3 / 6 | 0 | 1s |  |
| System_dev/Mod/Basic.cp | проверен | 29 / 1 / 0 | 0 | 2s |  |
| System_dev/Mod/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod/Clock.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/Co.cp | проверен | 0 / 0 / 1 | 0 | 1s |  |
| System_dev/Mod/CoTests.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/GcBench.cp | проверен | 59 / 4 / 47 | 0 | 72s |  |
| System_dev/Mod/GcMany.cp | проверен | 24 / 4 / 9 | 9 | 3s |  |
| System_dev/Mod/GcStack.cp | проверен | 4 / 0 / 3 | 1 | 0s |  |
| System_dev/Mod/GcStacks.cp | проверен | 33 / 1 / 14 | 0 | 2s |  |
| System_dev/Mod/Heap.cp | проверен | 14 / 1 / 2 | 1 | 1s |  |
| System_dev/Mod/Hooks.cp | проверен | 13 / 1 / 4 | 5 | 10s |  |
| System_dev/Mod/InHeap.cp | проверен | 71 / 11 / 13 | 0 | 7s |  |
| System_dev/Mod/Int64.cp | проверен | 0 / 2 / 0 | 5 | 0s |  |
| System_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Perf.cp | проверен | 6 / 1 / 6 | 0 | 1s |  |
| System_dev/Mod/PinCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinFree.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Pins.cp | проверен | 104 / 0 / 1 | 0 | 19s |  |
| System_dev/Mod/Pump.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| System_dev/Mod/Regs.cp | проверен | 12 / 1 / 0 | 0 | 0s |  |
| System_dev/Mod/Support.cp | проверен | 11 / 4 / 0 | 0 | 1s |  |
| System_dev/Mod/Tasks.cp | проверен | 237 / 31 / 157 | 3 | 65s |  |
| System_dev/Mod/ThreadBench.cp | проверен | 14 / 1 / 9 | 9 | 3s |  |
| System_dev/Mod/ThreadHeap.cp | проверен | 106 / 19 / 29 | 9 | 32s |  |
| System_dev/Mod/Tomb.cp | проверен | 2 / 0 / 3 | 5 | 1s |  |
| System_dev/Mod/TombCode.cp | проверен | 1 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/TombHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Trap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/TrapStack.cp | проверен | 0 / 2 / 1 | 3 | 1s |  |
| System_dev/Mod/TryTrap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/UnloadGuard.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/UnloadGuardCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/WorkerThread.cp | проверен | 9 / 7 / 10 | 6 | 3s |  |
| System_dev/Mod64/Bench.cp | проверен | 192 / 19 / 71 | 0 | 20s |  |
| System_dev/Mod64/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod64/Clock.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod64/Co.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| System_dev/Mod64/SchedTrap.cp | проверен | 24 / 6 / 3 | 1 | 2s |  |
| System_dev/Mod64/StackDirs.cp | проверен | 95 / 5 / 31 | 3 | 40s |  |
| System_dev/Mod64/TasksObj.cp | проверен | 2019 / 82 / 213 | 24 | 382s |  |
| System_dev/Mod64/TasksSim.cp | проверен | 212 / 24 / 60 | 58 | 155s | GUI |
| System_dev/Mod64/Unload.cp | проверен | 11 / 2 / 9 | 3 | 88s | GUI |
| System_dev/Mod64/UnloadCode.cp | проверен | 11 / 2 / 0 | 0 | 1s |  |
| System_dev/Mod64Active/ThreadRegBench.cp | проверен | 11 / 0 / 2 | 0 | 2s |  |
| System_dev/Mod64Active/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod64Active/WinTasks.cp | проверен | 94 / 9 / 19 | 0 | 7s |  |
| System_dev/Mod64Active/WinThreadHeap.cp | проверен | 86 / 16 / 15 | 7 | 9s |  |
| System_dev/ModActive/Os.cp | проверен | 17 / 14 / 23 | 8 | 9s |  |
| System_dev/ModActive/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/ModWin/WinPace.cp | проверен | 0 / 0 / 28 | 0 | 34s |  |
| Text/Mod/Cmds.cp | проверен | 40 / 14 / 19 | 50 | 157s | GUI |
| Text/Mod/Controllers.cp | проверен | 106 / 50 / 164 | 105 | 184s | GUI |
| Text/Mod/Mappers.cp | проверен | 140 / 33 / 86 | 17 | 157s | GUI |
| Text/Mod/Models.cp | проверен | 207 / 51 / 57 | 78 | 101s | GUI |
| Text/Mod/Rulers.cp | проверен | 211 / 95 / 378 | 105 | 205s | GUI |
| Text/Mod/Setters.cp | проверен | 138 / 32 / 3 | 24 | 17s | GUI |
| Text/Mod/Views.cp | проверен | 78 / 23 / 98 | 109 | 153s | GUI |
| Unit/Mod/Assert.cp | проверен | 188 / 13 / 93 | 1 | 30s |  |
| Unit/Mod/Runner.cp | проверен | 80 / 34 / 32 | 10 | 129s | GUI |
| Unit_dev/Mod/BadSetup.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Cyr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Example.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Main.cp | проверен | 5 / 1 / 0 | 2 | 1s | GUI |
| Unit_dev/Mod/Probe.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Web/Mod/Deflate.cp | проверен | 207 / 57 / 42 | 27 | 178s |  |
| Web/Mod/Hpack.cp | проверен | 15 / 25 / 81 | 41 | 157s |  |
| Web/Mod/Http.cp | проверен | 109 / 45 / 86 | 12 | 144s |  |
| Web/Mod/Json.cp | проверен | 59 / 18 / 4 | 4 | 87s |  |
| Web/Mod/Multipart.cp | проверен | 44 / 10 / 36 | 4 | 128s |  |
| Web/Mod/Ws.cp | проверен | 94 / 52 / 13 | 0 | 87s |  |
| Web/Mod/WsDeflate.cp | проверен | 70 / 12 / 18 | 5 | 47s |  |
| Web/ModActive/Chain.cp | проверен | 263 / 63 / 24 | 15 | 118s |  |
| Web/ModActive/Client.cp | проверен | 103 / 34 / 105 | 10 | 104s |  |
| Web/ModActive/Elm.cp | проверен | 108 / 38 / 249 | 42 | 166s |  |
| Web/ModActive/Form.cp | проверен | 274 / 94 / 37 | 179 | 129s |  |
| Web/ModActive/H2.cp | проверен | 335 / 50 / 74 | 60 | 221s |  |
| Web/ModActive/H2Client.cp | проверен | 75 / 17 / 25 | 35 | 140s |  |
| Web/ModActive/H3.cp | проверен | 195 / 34 / 25 | 54 | 179s |  |
| Web/ModActive/H3Transport.cp | проверен | 301 / 93 / 117 | 24 | 163s |  |
| Web/ModActive/Qpack.cp | проверен | 180 / 11 / 682 | 11 | 123s |  |
| Web/ModActive/Quic.cp | проверен | 122 / 6 / 9 | 109 | 103s |  |
| Web/ModActive/QuicCrypto.cp | проверен | 287 / 26 / 94 | 5 | 209s |  |
| Web/ModActive/QuicServer.cp | проверен | 36 / 6 / 3 | 6 | 4s |  |
| Web/ModActive/QuicWire.cp | проверен | 102 / 54 / 9 | 4 | 27s |  |
| Web/ModActive/Reload.cp | проверен | 14 / 0 / 9 | 3 | 19s |  |
| Web/ModActive/Reply.cp | проверен | 440 / 101 / 147 | 35 | 162s |  |
| Web/ModActive/Server.cp | проверен | 343 / 35 / 85 | 110 | 170s |  |
| Web/ModActive/Sse.cp | проверен | 117 / 27 / 163 | 0 | 89s |  |
| Web/ModActive/Static.cp | проверен | 91 / 12 / 32 | 2 | 45s |  |
| Web/ModActive/Tls.cp | проверен | 48 / 16 / 75 | 1 | 195s |  |
| Web/ModActive/Transport.cp | проверен | 137 / 33 / 21 | 3 | 65s |  |
| Web/ModActive/TransportH2.cp | проверен | 89 / 19 / 449 | 19 | 181s |  |
| Web/ModActive/Upload.cp | проверен | 54 / 10 / 26 | 0 | 7s |  |
| Web/ModActive/WsActor.cp | проверен | 121 / 37 / 28 | 0 | 33s |  |
| Web/ModActive/WsClient.cp | проверен | 114 / 19 / 330 | 4 | 169s |  |
| Web/ModActive/WsServer.cp | проверен | 251 / 28 / 61 | 3 | 117s |  |
| Web_dev/Mod/Bench.cp | проверен | 2 / 3 / 1 | 3 | 1s |  |
| Web_dev/Mod/BenchChain.cp | проверен | 13 / 7 / 2 | 1 | 3s |  |
| Web_dev/Mod/Chain.cp | проверен | 106 / 18 / 429 | 25 | 110s |  |
| Web_dev/Mod/Client.cp | проверен | 33 / 5 / 97 | 2 | 71s |  |
| Web_dev/Mod/Compress.cp | проверен | 103 / 17 / 122 | 17 | 196s |  |
| Web_dev/Mod/CompressServe.cp | проверен | 57 / 3 / 30 | 4 | 49s |  |
| Web_dev/Mod/Deflate.cp | проверен | 318 / 19 / 117 | 8 | 234s |  |
| Web_dev/Mod/DeflateData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/Early.cp | проверен | 12 / 5 / 12 | 6 | 23s |  |
| Web_dev/Mod/Elm.cp | проверен | 131 / 14 / 18 | 49 | 161s |  |
| Web_dev/Mod/Form.cp | проверен | 94 / 5 / 50 | 15 | 59s |  |
| Web_dev/Mod/H2.cp | проверен | 35 / 19 / 15 | 26 | 68s |  |
| Web_dev/Mod/H2Cli.cp | проверен | 103 / 13 / 122 | 4 | 204s |  |
| Web_dev/Mod/H2Client.cp | проверен | 59 / 12 / 297 | 14 | 160s |  |
| Web_dev/Mod/H2Compress.cp | проверен | 32 / 8 / 68 | 2 | 100s |  |
| Web_dev/Mod/H2Serve.cp | проверен | 14 / 14 / 7 | 8 | 9s |  |
| Web_dev/Mod/H2Tail.cp | проверен | 117 / 24 / 102 | 55 | 108s |  |
| Web_dev/Mod/H2Tls.cp | проверен | 61 / 11 / 173 | 3 | 199s |  |
| Web_dev/Mod/H2Up.cp | проверен | 83 / 39 / 31 | 29 | 71s |  |
| Web_dev/Mod/H3.cp | проверен | 67 / 16 / 123 | 24 | 153s |  |
| Web_dev/Mod/H3Serve.cp | проверен | 86 / 16 / 149 | 0 | 211s |  |
| Web_dev/Mod/H3Transport.cp | проверен | 78 / 35 / 123 | 41 | 176s |  |
| Web_dev/Mod/Hpack.cp | проверен | 78 / 2 / 5 | 10 | 29s |  |
| Web_dev/Mod/Http.cp | проверен | 40 / 4 / 44 | 14 | 51s |  |
| Web_dev/Mod/Json.cp | проверен | 164 / 47 / 62 | 2 | 56s |  |
| Web_dev/Mod/JsonPkg.cp | проверен | 54 / 1 / 18 | 3 | 3s |  |
| Web_dev/Mod/Multipart.cp | проверен | 75 / 21 / 53 | 16 | 88s |  |
| Web_dev/Mod/Qpack.cp | проверен | 171 / 4 / 89 | 1 | 136s |  |
| Web_dev/Mod/Quic.cp | проверен | 71 / 36 / 161 | 57 | 164s |  |
| Web_dev/Mod/QuicCrypto.cp | проверен | 163 / 11 / 11 | 6 | 39s |  |
| Web_dev/Mod/QuicData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/QuicServer.cp | проверен | 43 / 8 / 124 | 6 | 379s |  |
| Web_dev/Mod/QuicWire.cp | проверен | 5 / 2 / 10 | 1 | 0s |  |
| Web_dev/Mod/Reload.cp | проверен | 45 / 7 / 52 | 28 | 272s |  |
| Web_dev/Mod/ReloadApp.cp | проверен | 11 / 3 / 2 | 0 | 1s |  |
| Web_dev/Mod/ReloadAppB.cp | проверен | 11 / 3 / 2 | 0 | 2s |  |
| Web_dev/Mod/ReloadBox.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadChain.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadHalf.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadMulti.cp | проверен | 20 / 2 / 0 | 0 | 2s |  |
| Web_dev/Mod/ReloadMultiB.cp | проверен | 20 / 2 / 0 | 0 | 2s |  |
| Web_dev/Mod/ReloadNoClose.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Web_dev/Mod/ReloadRb.cp | проверен | 10 / 3 / 1 | 0 | 2s |  |
| Web_dev/Mod/ReloadRbB.cp | проверен | 10 / 3 / 1 | 0 | 1s |  |
| Web_dev/Mod/ReloadSrc.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadWsl.cp | проверен | 0 / 1 / 1 | 0 | 1s |  |
| Web_dev/Mod/Reply.cp | проверен | 43 / 6 / 29 | 9 | 49s |  |
| Web_dev/Mod/Server.cp | проверен | 57 / 23 / 36 | 31 | 125s |  |
| Web_dev/Mod/Sse.cp | проверен | 17 / 8 / 18 | 7 | 60s |  |
| Web_dev/Mod/Transport.cp | проверен | 47 / 0 / 13 | 2 | 43s |  |
| Web_dev/Mod/TransportH2.cp | проверен | 24 / 14 / 24 | 44 | 151s |  |
| Web_dev/Mod/Upload.cp | проверен | 101 / 36 / 53 | 22 | 225s |  |
| Web_dev/Mod/Ws.cp | проверен | 14 / 0 / 4 | 0 | 1s |  |
| Web_dev/Mod/WsActor.cp | проверен | 146 / 9 / 145 | 12 | 240s |  |
| Web_dev/Mod/WsClient.cp | проверен | 80 / 12 / 107 | 1 | 192s |  |
| Web_dev/Mod/WsDeflate.cp | проверен | 119 / 27 / 339 | 25 | 228s |  |
| Web_dev/Mod/WsDeflateCli.cp | проверен | 2 / 0 / 39 | 2 | 34s |  |
| Web_dev/Mod/WsEcho.cp | проверен | 0 / 4 / 0 | 3 | 1s |  |
| Web_dev/Mod/WsServer.cp | проверен | 12 / 14 / 47 | 13 | 80s |  |
| Web_dev/Mod/WsTls.cp | проверен | 49 / 10 / 131 | 3 | 356s |  |
| Web_dev/Mod/WtServe.cp | проверен | 103 / 23 / 135 | 0 | 105s |  |
| Web_dev/Mod64/Scale.cp | проверен | 32 / 5 / 23 | 4 | 51s |  |
| Win/Mod/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Backends.cp | проверен | 42 / 8 / 26 | 13 | 366s | GUI |
| Win/Mod/Bitmaps.cp | проверен | 287 / 7 / 12 | 10 | 273s | GUI |
| Win/Mod/CFrames.cp | проверен | 13 / 16 / 86 | 211 | 262s | GUI |
| Win/Mod/Clipboard.cp | проверен | 0 / 4 / 0 | 3 | 16s | GUI |
| Win/Mod/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 6s | GUI |
| Win/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 2s |  |
| Win/Mod/Console.cp | проверен | 0 / 0 / 0 | 5 | 7s |  |
| Win/Mod/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Dates.cp | проверен | 0 / 0 / 2 | 2 | 11s |  |
| Win/Mod/Dialog.cp | проверен | 11 / 6 / 21 | 26 | 208s | GUI |
| Win/Mod/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Env.cp | проверен | 11 / 5 / 2 | 2 | 8s |  |
| Win/Mod/Files.cp | проверен | 100 / 22 / 40 | 47 | 131s |  |
| Win/Mod/Files64.cp | проверен | 101 / 22 / 39 | 43 | 133s |  |
| Win/Mod/Fonts.cp | проверен | 51 / 12 / 57 | 16 | 151s | GUI |
| Win/Mod/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gui.cp | проверен | 0 / 0 / 0 | 2 | 9s |  |
| Win/Mod/Init.cp | проверен | 0 / 1 / 4 | 3 | 68s | GUI |
| Win/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 4 | 26s |  |
| Win/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 2s | GUI |
| Win/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/Kernel.cp | проверен | 3 / 5 / 11 | 19 | 23s |  |
| Win/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Mechanisms.cp | проверен | 12 / 12 / 31 | 26 | 241s | GUI |
| Win/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/PackedFiles.cp | проверен | 86 / 33 / 16 | 20 | 65s |  |
| Win/Mod/Pictures.cp | проверен | 282 / 8 / 1 | 11 | 138s | GUI |
| Win/Mod/Ports.cp | проверен | 134 / 12 / 62 | 25 | 199s | GUI |
| Win/Mod/Printers.cp | проверен | 42 / 4 / 30 | 8 | 137s | GUI |
| Win/Mod/Rasters.cp | проверен | 28 / 5 / 5 | 4 | 17s | GUI |
| Win/Mod/Registry.cp | проверен | 3 / 1 / 1 | 11 | 46s |  |
| Win/Mod/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 9s | GUI |
| Win/Mod/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/SqlOdbc.cp | проверен | 5 / 0 / 0 | 23 | 15s |  |
| Win/Mod/SqlOdbc3.cp | проверен | 5 / 0 / 0 | 23 | 14s |  |
| Win/Mod/TabFrames.cp | проверен | 77 / 12 / 90 | 9 | 231s | GUI |
| Win/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 13 | 70s | GUI |
| Win/Mod/Windows.cp | проверен | 27 / 7 / 16 | 85 | 226s | GUI |
| Win/Mod64/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Backends.cp | проверен | 44 / 8 / 24 | 12 | 407s | GUI |
| Win/Mod64/Bitmaps.cp | проверен | 300 / 8 / 15 | 9 | 263s | GUI |
| Win/Mod64/CFrames.cp | проверен | 13 / 16 / 90 | 211 | 222s | GUI |
| Win/Mod64/Clipboard.cp | проверен | 3 / 0 / 1 | 17 | 25s | GUI |
| Win/Mod64/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 3s | GUI |
| Win/Mod64/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Win/Mod64/Console.cp | проверен | 0 / 0 / 0 | 5 | 7s |  |
| Win/Mod64/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Dates.cp | проверен | 0 / 0 / 2 | 2 | 8s |  |
| Win/Mod64/Dialog.cp | проверен | 7 / 5 / 5 | 12 | 158s | GUI |
| Win/Mod64/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Env.cp | проверен | 14 / 5 / 2 | 1 | 10s |  |
| Win/Mod64/Files.cp | проверен | 153 / 19 / 94 | 23 | 135s |  |
| Win/Mod64/Files64.cp | проверен | 113 / 16 / 28 | 29 | 145s |  |
| Win/Mod64/Fonts.cp | проверен | 51 / 12 / 57 | 16 | 157s | GUI |
| Win/Mod64/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gui.cp | проверен | 0 / 0 / 0 | 1 | 7s |  |
| Win/Mod64/Init.cp | проверен | 0 / 1 / 5 | 3 | 74s | GUI |
| Win/Mod64/Kernel.cp | проверен | 14 / 1 / 38 | 31 | 120s |  |
| Win/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Win/Mod64/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Mechanisms.cp | проверен | 12 / 12 / 31 | 54 | 184s | GUI |
| Win/Mod64/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ntdll.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Pace.cp | проверен | 1 / 1 / 0 | 3 | 7s |  |
| Win/Mod64/PackedFiles.cp | проверен | 87 / 35 / 17 | 17 | 74s |  |
| Win/Mod64/Pictures.cp | проверен | 296 / 9 / 10 | 6 | 268s | GUI |
| Win/Mod64/Ports.cp | проверен | 168 / 13 / 124 | 19 | 176s | GUI |
| Win/Mod64/Printers.cp | проверен | 42 / 4 / 31 | 8 | 145s | GUI |
| Win/Mod64/Rasters.cp | проверен | 28 / 5 / 5 | 4 | 14s | GUI |
| Win/Mod64/Registry.cp | проверен | 3 / 1 / 1 | 11 | 42s |  |
| Win/Mod64/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 3s | GUI |
| Win/Mod64/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/SqlOdbc.cp | проверен | 5 / 0 / 0 | 23 | 12s |  |
| Win/Mod64/SqlOdbc3.cp | проверен | 5 / 0 / 0 | 23 | 12s |  |
| Win/Mod64/TabFrames.cp | проверен | 74 / 11 / 65 | 11 | 157s | GUI |
| Win/Mod64/TextConv.cp | проверен | 13 / 33 / 0 | 11 | 64s | GUI |
| Win/Mod64/Trace.cp | проверен | 41 / 1 / 7 | 1 | 9s |  |
| Win/Mod64/Windows.cp | проверен | 27 / 7 / 16 | 85 | 174s | GUI |
| Win/Mod64Active/AsyncWork.cp | проверен | 33 / 4 / 9 | 8 | 24s |  |
| Win/Mod64Active/BCrypt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Console.cp | проверен | 19 / 10 / 0 | 7 | 11s |  |
| Win/Mod64Active/Kernel.cp | проверен | 17 / 9 / 41 | 32 | 157s |  |
| Win/Mod64Active/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Os.cp | проверен | 65 / 12 / 34 | 2 | 55s |  |
| Win/Mod64Active/Sock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Xhtml/Mod/EntitySets.cp | проверен | 1 / 6 / 0 | 0 | 1s |  |
| Xhtml/Mod/Exporter.cp | проверен | 43 / 31 / 11 | 13 | 46s | GUI |
| Xhtml/Mod/StdFileWriters.cp | проверен | 68 / 14 / 90 | 6 | 93s |  |
| Xhtml/Mod/TextTableMarkers.cp | проверен | 58 / 1 / 11 | 0 | 3s | GUI |
| Xhtml/Mod/Writers.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
