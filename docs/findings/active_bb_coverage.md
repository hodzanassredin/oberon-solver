# Покрытие active_bb модулями (диалект CP)

Сгенерировано `scripts/sweep/sweep.sh` (прогон от 2026-12-23); см. `active_bb.md`. Числа: proved / failed / unknown режима безопасности; SKIPPED — число пропущенных процедур.

| модуль | статус | безопасность: proved / failed / unknown или причина | SKIPPED | время | GUI |
|---|---|---|---|---|---|
| Actor/ModActive/Dense.cp | проверен | 83 / 21 / 37 | 22 | 12s |  |
| Actor/ModActive/FileJournal.cp | проверен | 42 / 30 / 89 | 8 | 155s |  |
| Actor/ModActive/Flow.cp | проверен | 164 / 38 / 56 | 0 | 18s |  |
| Actor/ModActive/Journal.cp | проверен | 109 / 9 / 56 | 1 | 76s |  |
| Actor/ModActive/KvJournal.cp | проверен | 129 / 16 / 28 | 9 | 167s |  |
| Actor/ModActive/Rx.cp | проверен | 150 / 15 / 2227 | 146 | 154s |  |
| Actor/ModActive/Seq.cp | проверен | 171 / 14 / 44 | 28 | 31s |  |
| Actor/ModActive/V.cp | проверен | 68 / 23 / 75 | 463 | 153s |  |
| Actor/ModActive/VDebug.cp | проверен | 44 / 18 / 31 | 18 | 154s |  |
| Actor/ModActive/VDebugView.cp | проверен | 3 / 7 / 3 | 25 | 76s | GUI |
| Actor/ModActive/VGrain.cp | проверен | 49 / 28 / 479 | 326 | 517s |  |
| Actor/ModActive/VHash.cp | проверен | 16 / 6 / 10 | 0 | 34s |  |
| Actor/ModActive/VJournal.cp | проверен | 54 / 32 / 12 | 22 | 97s |  |
| Actor/ModActive/VNet.cp | проверен | 29 / 12 / 153 | 37 | 176s |  |
| Actor/ModActive/VNetTcp.cp | проверен | 99 / 15 / 27 | 9 | 47s |  |
| Actor/ModActive/VOs.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VOs__Lin.cp | проверен | 1 / 2 / 2 | 2 | 0s |  |
| Actor/ModActive/VOs__Win.cp | проверен | 10 / 1 / 3 | 5 | 0s |  |
| Actor/ModActive/VPersist.cp | проверен | 118 / 21 / 47 | 57 | 37s |  |
| Actor/ModActive/VRemind.cp | проверен | 7 / 13 / 13 | 49 | 11s |  |
| Actor/ModActive/VSec.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VSim.cp | проверен | 7 / 9 / 146 | 35 | 154s |  |
| Actor/ModActive/VSimNet.cp | проверен | 22 / 3 / 1 | 0 | 2s |  |
| Actor/ModActive/VStream.cp | проверен | 67 / 11 / 10 | 31 | 49s |  |
| Actor/ModActive/VTask.cp | проверен | 125 / 26 / 8 | 106 | 66s |  |
| Actor/ModActive/VTls.cp | проверен | 33 / 7 / 7 | 76 | 98s |  |
| Actor/ModActive/VWindow.cp | проверен | 45 / 32 / 20 | 1 | 137s |  |
| Actor_dev/Mod/Atomic.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/Dense.cp | проверен | 273 / 63 / 92 | 2 | 112s |  |
| Actor_dev/Mod/DenseStress.cp | проверен | 18 / 9 / 15 | 8 | 98s |  |
| Actor_dev/Mod/DenseUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/DenseUnloadCode.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Actor_dev/Mod/Flow.cp | проверен | 528 / 321 / 451 | 10 | 153s |  |
| Actor_dev/Mod/GdbProbe.cp | проверен | 29 / 11 / 33 | 0 | 9s |  |
| Actor_dev/Mod/GrainUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/GrainUnloadCode.cp | проверен | 0 / 14 / 1 | 0 | 1s |  |
| Actor_dev/Mod/LayoutProbe.cp | проверен | 12 / 3 / 93 | 100 | 153s |  |
| Actor_dev/Mod/Rx.cp | проверен | 322 / 125 / 1450 | 63 | 154s |  |
| Actor_dev/Mod/Seq.cp | проверен | 312 / 107 / 42 | 3 | 159s |  |
| Actor_dev/Mod/Swap.cp | проверен | 151 / 0 / 153 | 0 | 78s |  |
| Actor_dev/Mod/SwapArr1.cp | проверен | 278 / 5 / 1 | 0 | 5s |  |
| Actor_dev/Mod/SwapArr2.cp | проверен | 268 / 14 / 1 | 0 | 4s |  |
| Actor_dev/Mod/SwapArr3.cp | проверен | 62 / 3 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapGrid1.cp | проверен | 0 / 0 / 0 | 13 | 6s |  |
| Actor_dev/Mod/SwapGrid2.cp | проверен | 0 / 0 / 0 | 13 | 3s |  |
| Actor_dev/Mod/SwapHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK1.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK2.cp | проверен | 24 / 0 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapMsg.cp | проверен | 0 / 2 / 2 | 0 | 0s |  |
| Actor_dev/Mod/SwapRx1.cp | проверен | 576 / 323 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapRx2.cp | проверен | 576 / 323 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapRx3.cp | проверен | 576 / 323 / 0 | 0 | 11s |  |
| Actor_dev/Mod/SwapSame.cp | проверен | 24 / 1 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSameB.cp | проверен | 36 / 2 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapSameUse.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSeq1.cp | проверен | 110 / 24 / 0 | 0 | 37s |  |
| Actor_dev/Mod/SwapSeq2.cp | проверен | 110 / 24 / 0 | 0 | 37s |  |
| Actor_dev/Mod/SwapV1.cp | проверен | 72 / 4 / 13 | 0 | 0s |  |
| Actor_dev/Mod/SwapV2.cp | проверен | 60 / 5 / 13 | 0 | 1s |  |
| Actor_dev/Mod/ThreadsLibc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/ThreadsProbe.cp | проверен | 67 / 17 / 7 | 14 | 72s |  |
| Actor_dev/Mod/V.cp | проверен | 133 / 11 / 31 | 21 | 127s |  |
| Actor_dev/Mod/VAnts.cp | проверен | 460 / 37 / 727 | 0 | 567s |  |
| Actor_dev/Mod/VAntsNet.cp | проверен | 25 / 36 / 79 | 64 | 154s |  |
| Actor_dev/Mod/VAntsStress.cp | проверен | 3 / 1 / 53 | 4 | 153s |  |
| Actor_dev/Mod/VAntsTest.cp | проверен | 18 / 5 / 23 | 2 | 16s |  |
| Actor_dev/Mod/VDebug.cp | проверен | 109 / 11 / 15 | 17 | 129s | GUI |
| Actor_dev/Mod/VDebugGui.cp | проверен | 14 / 4 / 4 | 1 | 5s | GUI |
| Actor_dev/Mod/VGrain.cp | проверен | 1262 / 45 / 12 | 24 | 150s |  |
| Actor_dev/Mod/VGrainLog.cp | проверен | 84 / 15 / 25 | 8 | 153s |  |
| Actor_dev/Mod/VGrainPar.cp | проверен | 1389 / 49 / 929 | 18 | 154s |  |
| Actor_dev/Mod/VGrainStress.cp | проверен | 172 / 17 / 78 | 4 | 153s |  |
| Actor_dev/Mod/VJournal.cp | проверен | 453 / 38 / 38 | 12 | 153s |  |
| Actor_dev/Mod/VNet.cp | проверен | 188 / 14 / 22 | 9 | 82s |  |
| Actor_dev/Mod/VNetTcp.cp | проверен | 60 / 4 / 37 | 0 | 46s |  |
| Actor_dev/Mod/VNode.cp | проверен | 110 / 14 / 1 | 9 | 93s |  |
| Actor_dev/Mod/VOs.cp | проверен | 27 / 14 / 28 | 0 | 6s |  |
| Actor_dev/Mod/VPar.cp | проверен | 432 / 7 / 6 | 191 | 100s |  |
| Actor_dev/Mod/VPersist.cp | проверен | 196 / 37 / 1372 | 359 | 154s |  |
| Actor_dev/Mod/VProf.cp | проверен | 58 / 3 / 11 | 7 | 26s |  |
| Actor_dev/Mod/VProfBench.cp | проверен | 29 / 0 / 0 | 3 | 2s |  |
| Actor_dev/Mod/VProfBenchOn.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Actor_dev/Mod/VProfBenchSamp.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Actor_dev/Mod/VRemind.cp | проверен | 290 / 14 / 139 | 6 | 154s |  |
| Actor_dev/Mod/VRemindStress.cp | проверен | 6 / 3 / 2 | 20 | 12s |  |
| Actor_dev/Mod/VSim.cp | проверен | 461 / 12 / 82 | 4 | 153s |  |
| Actor_dev/Mod/VSimNet.cp | проверен | 62 / 9 / 22 | 6 | 98s |  |
| Actor_dev/Mod/VStream.cp | проверен | 187 / 15 / 15 | 18 | 118s |  |
| Actor_dev/Mod/VStress.cp | проверен | 473 / 35 / 72 | 9 | 153s |  |
| Actor_dev/Mod/VStressUtil.cp | проверен | 10 / 7 / 10 | 0 | 3s |  |
| Actor_dev/Mod/VSup.cp | проверен | 253 / 13 / 71 | 0 | 95s |  |
| Actor_dev/Mod/VTask.cp | проверен | 118 / 1 / 77 | 0 | 90s |  |
| Actor_dev/Mod/VTls.cp | проверен | 38 / 4 / 20 | 81 | 129s |  |
| Actor_dev/Mod/VTlsData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/VWindow.cp | проверен | 404 / 25 / 24 | 10 | 154s |  |
| Actor_dev/Mod/VWorkers.cp | проверен | 6 / 4 / 1 | 17 | 7s |  |
| Actor_dev/Mod/ZeroProbe.cp | проверен | 106 / 5 / 16 | 7 | 67s |  |
| Actor_dev/Mod64/VGui.cp | проверен | 35 / 1 / 9 | 2 | 2s |  |
| Aitools/Mod/ExportBlackBox.cp | проверен | 12 / 3 / 5 | 5 | 7s | GUI |
| Aitools/Mod/ImportCp.cp | проверен | 22 / 2 / 8 | 1 | 50s | GUI |
| Async/Mod64/WinSock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Async/Mod64Active/Computon.cp | проверен | 69 / 17 / 11 | 31 | 30s |  |
| Async/Mod64Active/Mpi.cp | проверен | 16 / 9 / 1 | 10 | 86s |  |
| Async/Mod64Active/Work.cp | проверен | 5 / 0 / 1 | 5 | 0s |  |
| Async/Mod64Active/WorkLin.cp | проверен | 18 / 0 / 2 | 10 | 1s |  |
| Async/ModActive/Chan.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Async/ModActive/Event.cp | проверен | 180 / 158 / 15 | 4 | 135s |  |
| Async/ModActive/IO.cp | проверен | 13 / 2 / 10 | 0 | 13s |  |
| Async/ModActive/Once.cp | проверен | 102 / 3 / 0 | 0 | 1s |  |
| Async/ModActive/Proto.cp | проверен | 95 / 30 / 21 | 9 | 102s |  |
| Async/ModActive/Select.cp | проверен | 115 / 18 / 19 | 14 | 26s |  |
| Async/ModActive/Stm.cp | проверен | 94 / 148 / 42 | 15 | 137s |  |
| Async_dev/Mod/Channels.cp | проверен | 217 / 20 / 104 | 0 | 53s |  |
| Async_dev/Mod/CtxChan.cp | проверен | 320 / 10 / 102 | 0 | 70s |  |
| Async_dev/Mod/CtxSleep.cp | проверен | 72 / 5 / 19 | 0 | 4s |  |
| Async_dev/Mod/Events.cp | проверен | 192 / 6 / 297 | 24 | 153s |  |
| Async_dev/Mod/IO.cp | проверен | 87 / 3 / 162 | 0 | 153s |  |
| Async_dev/Mod/Poller.cp | проверен | 61 / 9 / 179 | 1 | 153s |  |
| Async_dev/Mod/Protocol.cp | проверен | 70 / 10 / 55 | 0 | 35s |  |
| Async_dev/Mod/Stm.cp | проверен | 80 / 10 / 26 | 27 | 12s |  |
| Async_dev/Mod64/Bench.cp | проверен | 176 / 12 / 134 | 5 | 105s |  |
| Async_dev/Mod64/Computons.cp | проверен | 113 / 4 / 55 | 3 | 66s |  |
| Async_dev/Mod64/Mpi.cp | проверен | 27 / 1 / 13 | 0 | 8s |  |
| Async_dev/Mod64/Stacks.cp | проверен | 100 / 6 / 59 | 1 | 64s |  |
| Async_dev/Mod64/Workers.cp | проверен | 7 / 0 / 17 | 3 | 57s |  |
| Async_dev/Mod64Active/WinWorkers.cp | проверен | 1 / 0 / 5 | 7 | 123s |  |
| Cas/Mod/Change.cp | проверен | 67 / 14 / 71 | 10 | 154s |  |
| Cas/Mod/Chunk.cp | проверен | 32 / 3 / 0 | 0 | 3s |  |
| Cas/Mod/Files.cp | проверен | 22 / 3 / 14 | 4 | 2s |  |
| Cas/Mod/Hash.cp | проверен | 38 / 8 / 273 | 0 | 156s |  |
| Cas/Mod/Store.cp | проверен | 83 / 4 / 7 | 0 | 3s |  |
| Cas/Mod/Tree.cp | проверен | 62 / 11 / 15 | 1 | 83s |  |
| Cas_dev/Mod/Bench.cp | проверен | 7 / 0 / 2 | 4 | 12s |  |
| Cas_dev/Mod/Change.cp | проверен | 28 / 6 / 46 | 0 | 4s |  |
| Cas_dev/Mod/Chunk.cp | проверен | 9 / 1 / 0 | 8 | 32s |  |
| Cas_dev/Mod/Hash.cp | проверен | 50 / 7 / 20 | 1 | 1s |  |
| Cas_dev/Mod/Store.cp | проверен | 130 / 9 / 71 | 1 | 24s |  |
| Cas_dev/Mod/Tree.cp | проверен | 28 / 5 / 17 | 9 | 50s |  |
| Check/Mod/CCallAlias.cp | проверен | 2 / 0 / 22 | 0 | 1s |  |
| Check/Mod/Callback64.cp | проверен | 0 / 2 / 1 | 2 | 0s |  |
| Check/Mod/Callback64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Callback64Native.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Callback64Probe.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Charts.cp | проверен | 470 / 3 / 946 | 9 | 153s | GUI |
| Check/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Check/Mod/CodeDataGap.cp | проверен | 12 / 0 / 4 | 0 | 0s |  |
| Check/Mod/Combo.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Compiler64.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Check/Mod/DialogGet.cp | проверен | 0 / 1 / 0 | 5 | 0s |  |
| Check/Mod/Elf64.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Elf64State.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Files64.cp | проверен | 7 / 1 / 2 | 0 | 1s |  |
| Check/Mod/HeapSpy.cp | проверен | 16 / 0 / 0 | 1 | 4s | GUI |
| Check/Mod/HeapSpyAuto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/HrKernel32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/HrTest.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/HrUser32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/InsistentActions.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Kernel2.cp | проверен | 65 / 1 / 21 | 1 | 153s |  |
| Check/Mod/Librarian.cp | проверен | 4 / 1 / 2 | 0 | 1s | GUI |
| Check/Mod/LinDrag64.cp | проверен | 0 / 0 / 0 | 4 | 2s | GUI |
| Check/Mod/LinDragAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinGtk3.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LinGtk3Auto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4.cp | проверен | 17 / 0 / 4 | 9 | 128s | GUI |
| Check/Mod/LinGtk4Auto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4Manual.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinGui64.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Check/Mod/LinGuiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinHeap64.cp | проверен | 4 / 1 / 0 | 6 | 1s |  |
| Check/Mod/LinMath64.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinPrinting.cp | проверен | 0 / 0 / 3 | 3 | 26s | GUI |
| Check/Mod/LinPrintingAuto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinScroll.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Check/Mod/LinScrollAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinSignalApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinSignals.cp | проверен | 10 / 4 / 8 | 1 | 2s |  |
| Check/Mod/LinTextDrag.cp | проверен | 0 / 0 / 2 | 1 | 0s | GUI |
| Check/Mod/LinTextDragAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LoaderBroken.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Check/Mod/LoaderDep.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Check/Mod/LoaderLegacy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LoaderPlugin.cp | заблокирован | процедура импорта `N.RtlLookupFunctionEntry` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/LoaderState.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Log.cp | проверен | 110 / 15 / 37 | 0 | 140s |  |
| Check/Mod/Loop.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Check/Mod/Math64.cp | проверен | 0 / 2 / 0 | 19 | 0s |  |
| Check/Mod/MaxMemory.cp | проверен | 13 / 0 / 1 | 0 | 0s |  |
| Check/Mod/MdiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/MdiColorAuto32.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/MdiFramework64.cp | проверен | 1 / 0 / 0 | 1 | 90s | GUI |
| Check/Mod/Multiline.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Pe64Dep.cp | проверен | 0 / 2 / 0 | 0 | 5s |  |
| Check/Mod/Pe64Main.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64MainGui.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64User32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResourceApi64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResources32.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/PeResources64.cp | проверен | 1 / 0 / 5 | 0 | 1s |  |
| Check/Mod/Position.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Check/Mod/RastersPng.cp | проверен | 3 / 1 / 2 | 2 | 0s | GUI |
| Check/Mod/RealFormat64.cp | проверен | 0 / 1 / 2 | 1 | 0s |  |
| Check/Mod/SandBox.cp | проверен | 2 / 1 / 1 | 2 | 1s |  |
| Check/Mod/Selectors.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/SymLinks.cp | проверен | 12 / 2 / 4 | 0 | 1s |  |
| Check/Mod/TestHr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/TimedExecute.cp | проверен | 0 / 0 / 3 | 0 | 0s |  |
| Check/Mod/Wheeler.cp | проверен | 350 / 2 / 4 | 0 | 10s | GUI |
| Check/Mod/WinApi64.cp | заблокирован | тип импорта `A.IMAGE_OPTIONAL_HEADER64` не выражен в заглушке |  |  |  |
| Check/Mod/WinBitmapLayout64.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Check/Mod/WinCFrames64.cp | проверен | 4 / 2 / 0 | 1 | 109s | GUI |
| Check/Mod/WinCFramesLayout64.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Check/Mod/WinClipboard64.cp | проверен | 2 / 1 / 1 | 3 | 90s | GUI |
| Check/Mod/WinClipboardConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinColor32.cp | проверен | 0 / 0 / 0 | 5 | 30s | GUI |
| Check/Mod/WinColor64.cp | проверен | 0 / 1 / 0 | 3 | 97s | GUI |
| Check/Mod/WinCtlLayout64.cp | проверен | 0 / 0 / 0 | 0 | 2s |  |
| Check/Mod/WinDrag64.cp | проверен | 2 / 3 / 17 | 9 | 157s | GUI |
| Check/Mod/WinDragConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinDragProbe64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/WinExternal64.cp | проверен | 0 / 0 / 1 | 3 | 22s | GUI |
| Check/Mod/WinExternalConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinFiles64.cp | проверен | 5 / 3 / 4 | 10 | 131s |  |
| Check/Mod/WinFilesLong64.cp | проверен | 5 / 3 / 4 | 16 | 134s |  |
| Check/Mod/WinFramework64.cp | проверен | 3 / 0 / 1 | 3 | 144s | GUI |
| Check/Mod/WinFrameworkAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinGui64.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Check/Mod/WinGuiConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinHeap64.cp | проверен | 5 / 2 / 3 | 6 | 87s | GUI |
| Check/Mod/WinHeapConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinKernel64.cp | проверен | 0 / 3 / 0 | 1 | 48s |  |
| Check/Mod/WinKernel64Recovery.cp | проверен | 0 / 4 / 1 | 3 | 156s |  |
| Check/Mod/WinKernel64Recursive.cp | проверен | 0 / 2 / 0 | 0 | 6s |  |
| Check/Mod/WinLoader64.cp | заблокирован | процедура импорта `WinKernel.WkWrite` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinMMLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinMath64.cp | проверен | 0 / 1 / 0 | 1 | 10s |  |
| Check/Mod/WinNetLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinPrinting64.cp | проверен | 0 / 1 / 0 | 2 | 102s | GUI |
| Check/Mod/WinProfiler64.cp | проверен | 3 / 0 / 1 | 1 | 71s |  |
| Check/Mod/WinProfilerAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinRealFormat64.cp | проверен | 0 / 0 / 0 | 1 | 5s |  |
| Check/Mod/WinStartup64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinSubsystem64.cp | проверен | 0 / 0 / 0 | 2 | 92s |  |
| Check/Mod/WinV24Layout64.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Check/Mod/WindowsTitles.cp | проверен | 1 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod64/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Com/Mod/Aggregate.cp | проверен | 3 / 0 / 1 | 10 | 97s |  |
| Com/Mod/Connect.cp | проверен | 11 / 2 / 3 | 33 | 98s |  |
| Com/Mod/Debug.cp | проверен | 10 / 1 / 0 | 10 | 107s | GUI |
| Com/Mod/Enum.cp | проверен | 62 / 8 / 3 | 11 | 104s |  |
| Com/Mod/EnumRect.cp | проверен | 33 / 1 / 2 | 0 | 47s |  |
| Com/Mod/InterfaceGen.cp | проверен | 0 / 0 / 0 | 9 | 44s | GUI |
| Com/Mod/Koala.cp | проверен | 0 / 2 / 0 | 2 | 18s |  |
| Com/Mod/KoalaDll.cp | проверен | 0 / 3 / 0 | 2 | 19s |  |
| Com/Mod/KoalaExe.cp | проверен | 0 / 3 / 0 | 5 | 31s |  |
| Com/Mod/KoalaTst.cp | проверен | 6 / 1 / 0 | 1 | 31s |  |
| Com/Mod/Object.cp | проверен | 5 / 4 / 0 | 31 | 94s |  |
| Com/Mod/PhoneBook.cp | проверен | 13 / 5 / 3 | 3 | 67s |  |
| Com/Mod/PhoneBookActiveX.cp | проверен | 14 / 5 / 11 | 6 | 102s |  |
| Com/Mod/PhoneBookClient.cp | проверен | 0 / 0 / 0 | 1 | 36s |  |
| Com/Mod/Tools.cp | проверен | 0 / 0 / 0 | 20 | 63s |  |
| Com/Mod/TypeLibs.cp | проверен | 9 / 1 / 0 | 30 | 96s | GUI |
| Comm/Mod/ObxStreamsClient.cp | проверен | 34 / 2 / 7 | 1 | 5s | GUI |
| Comm/Mod/ObxStreamsServer.cp | проверен | 17 / 2 / 8 | 1 | 7s | GUI |
| Comm/Mod/Streams.cp | проверен | 0 / 4 / 2 | 0 | 93s |  |
| Comm/Mod/TCP.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Comm/Mod/TCP__Fbsd.cp | проверен | 91 / 15 / 22 | 7 | 16s |  |
| Comm/Mod/TCP__Lin.cp | проверен | 76 / 15 / 17 | 8 | 14s |  |
| Comm/Mod/TCP__Nbsd.cp | проверен | 91 / 15 / 22 | 7 | 15s |  |
| Comm/Mod/TCP__Obsd.cp | проверен | 91 / 15 / 22 | 7 | 16s |  |
| Comm/Mod/TCP__Win.cp | проверен | 44 / 11 / 13 | 18 | 136s |  |
| Comm/Mod/V24.cp | проверен | 0 / 10 / 0 | 5 | 1s |  |
| Comm/Mod/V24__Fbsd.cp | проверен | 54 / 19 / 17 | 1 | 2s |  |
| Comm/Mod/V24__Lin.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Nbsd.cp | проверен | 54 / 19 / 17 | 1 | 2s |  |
| Comm/Mod/V24__Obsd.cp | проверен | 54 / 19 / 17 | 1 | 2s |  |
| Comm/Mod/V24__Win.cp | проверен | 68 / 26 / 30 | 4 | 177s |  |
| Comm_dev/Mod/Fixes.cp | проверен | 19 / 0 / 13 | 0 | 15s |  |
| Comm_dev/Mod/FixesLin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Comm_dev/Mod64/Resolver.cp | проверен | 3 / 0 / 9 | 1 | 1s |  |
| Cons/Mod/Compiler.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Cons/Mod/Fonts.cp | проверен | 4 / 4 / 2 | 0 | 81s | GUI |
| Cons/Mod/Interp.cp | проверен | 1 / 2 / 6 | 4 | 15s | GUI |
| Cons/Mod/Log.cp | проверен | 19 / 2 / 9 | 2 | 17s |  |
| Cons/Mod/Windows.cp | проверен | 14 / 35 / 2 | 1 | 9s | GUI |
| Crypto/Mod/AES.cp | проверен | 300 / 2 / 370 | 4 | 160s |  |
| Crypto/Mod/ARC4.cp | проверен | 53 / 16 / 2 | 1 | 6s |  |
| Crypto/Mod/ASN1.cp | проверен | 111 / 7 / 10 | 1 | 67s |  |
| Crypto/Mod/AesNi.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/AosBIT.cp | проверен | 43 / 30 / 1 | 9 | 17s |  |
| Crypto/Mod/AosBigNumbers.cp | проверен | 109 / 27 / 207 | 41 | 153s |  |
| Crypto/Mod/AosClock.cp | проверен | 26 / 1 / 12 | 0 | 2s |  |
| Crypto/Mod/AosCommStreams.cp | проверен | 9 / 5 / 0 | 6 | 1s |  |
| Crypto/Mod/AosCompat.cp | проверен | 67 / 53 / 3 | 43 | 36s |  |
| Crypto/Mod/AosDates.cp | проверен | 274 / 53 / 217 | 3 | 154s |  |
| Crypto/Mod/AosFileStreams.cp | проверен | 56 / 17 / 12 | 9 | 10s |  |
| Crypto/Mod/AosIP.cp | проверен | 92 / 0 / 25 | 3 | 42s |  |
| Crypto/Mod/AosPipes.cp | проверен | 19 / 14 / 105 | 3 | 161s |  |
| Crypto/Mod/AosRandom.cp | проверен | 188 / 15 / 2 | 4 | 244s |  |
| Crypto/Mod/AosRealConversions.cp | проверен | 0 / 7 / 0 | 7 | 0s |  |
| Crypto/Mod/AosStreams.cp | проверен | 69 / 13 / 1874 | 70 | 158s |  |
| Crypto/Mod/AosStrings.cp | проверен | 137 / 26 / 1217 | 17 | 154s |  |
| Crypto/Mod/AosTCP.cp | проверен | 24 / 2 / 0 | 2 | 1s |  |
| Crypto/Mod/Arch.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Crypto/Mod/Base64.cp | проверен | 144 / 26 / 38 | 0 | 12s |  |
| Crypto/Mod/Blowfish.cp | проверен | 358 / 6 / 0 | 8 | 97s |  |
| Crypto/Mod/CAST.cp | проверен | 46 / 15 / 1205 | 6 | 170s |  |
| Crypto/Mod/ChaCha20.cp | проверен | 63 / 4 / 96 | 7 | 155s |  |
| Crypto/Mod/Ciphers.cp | проверен | 72 / 11 / 17 | 2 | 12s |  |
| Crypto/Mod/Cnsa.cp | проверен | 67 / 8 / 23 | 1 | 112s |  |
| Crypto/Mod/DES.cp | проверен | 241 / 6 / 30 | 4 | 77s |  |
| Crypto/Mod/DES3.cp | проверен | 35 / 4 / 0 | 4 | 1s |  |
| Crypto/Mod/DiffieHellman.cp | проверен | 14 / 2 / 0 | 2 | 21s |  |
| Crypto/Mod/EC.cp | проверен | 65 / 6 / 177 | 19 | 153s |  |
| Crypto/Mod/ECDSA.cp | проверен | 85 / 9 / 5 | 0 | 23s |  |
| Crypto/Mod/Ed25519.cp | проверен | 100 / 6 / 8 | 3 | 114s |  |
| Crypto/Mod/FieldElement.cp | проверен | 123 / 4 / 0 | 7 | 4s |  |
| Crypto/Mod/Fortuna.cp | проверен | 100 / 36 / 39 | 7 | 97s |  |
| Crypto/Mod/FortunaRng.cp | проверен | 119 / 28 / 43 | 8 | 75s |  |
| Crypto/Mod/Gcm.cp | проверен | 65 / 8 / 75 | 18 | 153s |  |
| Crypto/Mod/HKDF.cp | проверен | 37 / 0 / 17 | 0 | 16s |  |
| Crypto/Mod/HMAC.cp | проверен | 64 / 8 / 18 | 0 | 8s |  |
| Crypto/Mod/Hashes.cp | проверен | 4 / 3 / 0 | 2 | 0s |  |
| Crypto/Mod/IDEA.cp | проверен | 29 / 4 / 137 | 6 | 167s |  |
| Crypto/Mod/KeccakF1600.cp | проверен | 167 / 4 / 7 | 7 | 86s |  |
| Crypto/Mod/KeccakSponge.cp | проверен | 102 / 20 / 35 | 0 | 38s |  |
| Crypto/Mod/LMS.cp | проверен | 394 / 31 / 367 | 11 | 153s |  |
| Crypto/Mod/MD5.cp | проверен | 41 / 4 / 64 | 3 | 106s |  |
| Crypto/Mod/MLDSA.cp | проверен | 88 / 30 / 3 | 40 | 122s |  |
| Crypto/Mod/MLKEM.cp | проверен | 26 / 12 / 0 | 32 | 98s |  |
| Crypto/Mod/ModExp.cp | проверен | 5 / 2 / 2 | 4 | 33s |  |
| Crypto/Mod/MontAsm.cp | проверен | 9 / 7 / 0 | 3 | 0s |  |
| Crypto/Mod/OcspFetch.cp | проверен | 105 / 7 / 26 | 3 | 44s |  |
| Crypto/Mod/OsRandom.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Crypto/Mod/OsRandom__Lin.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Crypto/Mod/OsRandom__Win.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/PKCS1.cp | проверен | 157 / 15 / 68 | 0 | 153s |  |
| Crypto/Mod/PKCS8.cp | проверен | 142 / 29 / 560 | 2 | 510s |  |
| Crypto/Mod/PSS.cp | проверен | 97 / 4 / 264 | 0 | 153s |  |
| Crypto/Mod/Primes.cp | проверен | 18 / 1 / 2 | 8 | 95s |  |
| Crypto/Mod/RSA.cp | проверен | 180 / 15 / 51 | 0 | 31s |  |
| Crypto/Mod/SHA1.cp | проверен | 0 / 16 / 179 | 4 | 161s |  |
| Crypto/Mod/SHA256.cp | проверен | 0 / 0 / 2 | 10 | 161s |  |
| Crypto/Mod/SHA3.cp | проверен | 5 / 3 / 1 | 4 | 0s |  |
| Crypto/Mod/SHA384.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/SHA512.cp | проверен | 59 / 0 / 109 | 6 | 154s |  |
| Crypto/Mod/SLHDSA.cp | проверен | 394 / 60 / 102 | 27 | 154s |  |
| Crypto/Mod/Sha512Sse.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/SigState.cp | проверен | 114 / 20 / 8 | 2 | 15s |  |
| Crypto/Mod/TCPServices.cp | проверен | 16 / 5 / 7 | 3 | 17s |  |
| Crypto/Mod/TLS.cp | проверен | 33 / 1 / 171 | 337 | 158s |  |
| Crypto/Mod/TLSPush.cp | проверен | 108 / 26 / 19 | 8 | 28s |  |
| Crypto/Mod/TLSStream.cp | проверен | 7 / 4 / 3 | 5 | 2s |  |
| Crypto/Mod/Utils.cp | проверен | 342 / 122 / 49 | 1 | 110s |  |
| Crypto/Mod/X25519.cp | проверен | 146 / 5 / 13 | 0 | 162s |  |
| Crypto/Mod/X509.cp | проверен | 244 / 0 / 35 | 74 | 121s |  |
| Crypto/Mod/XMSS.cp | проверен | 491 / 32 / 55 | 19 | 140s |  |
| Crypto/Mod64/Arch.cp | проверен | 0 / 1 / 0 | 2 | 1s |  |
| Crypto_dev/Mod/Arch.cp | проверен | 58 / 3 / 1 | 4 | 70s |  |
| Crypto_dev/Mod/BigNumbers.cp | проверен | 73 / 2 / 152 | 9 | 156s |  |
| Crypto_dev/Mod/ChaCha20.cp | проверен | 31 / 4 / 13 | 3 | 2s |  |
| Crypto_dev/Mod/Ciphers.cp | проверен | 150 / 2 / 41 | 0 | 14s |  |
| Crypto_dev/Mod/Cnsa.cp | проверен | 16 / 3 / 6 | 0 | 2s |  |
| Crypto_dev/Mod/DH.cp | проверен | 24 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/EC.cp | проверен | 101 / 4 / 61 | 1 | 10s |  |
| Crypto_dev/Mod/ECDSA.cp | проверен | 72 / 5 / 70 | 2 | 7s |  |
| Crypto_dev/Mod/Ed25519.cp | проверен | 7 / 4 / 10 | 2 | 1s |  |
| Crypto_dev/Mod/Gcm.cp | проверен | 43 / 2 / 4 | 3 | 1s |  |
| Crypto_dev/Mod/HKDF.cp | проверен | 6 / 2 / 1 | 4 | 1s |  |
| Crypto_dev/Mod/HMAC.cp | проверен | 108 / 4 / 10 | 2 | 6s |  |
| Crypto_dev/Mod/Hashes.cp | проверен | 103 / 3 / 46 | 0 | 4s |  |
| Crypto_dev/Mod/HeapHist.cp | проверен | 14 / 5 / 5 | 4 | 84s |  |
| Crypto_dev/Mod/Hosts.cp | проверен | 48 / 33 / 5 | 1 | 64s |  |
| Crypto_dev/Mod/LMS.cp | проверен | 126 / 21 / 206 | 5 | 160s |  |
| Crypto_dev/Mod/LMSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSA.cp | проверен | 51 / 7 / 201 | 16 | 175s |  |
| Crypto_dev/Mod/MLDSACerts.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSAData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLKEM.cp | проверен | 54 / 8 / 39 | 11 | 149s |  |
| Crypto_dev/Mod/MLKEMData.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/O35.cp | проверен | 19 / 5 / 31 | 6 | 547s |  |
| Crypto_dev/Mod/O35Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/Ocsp.cp | проверен | 10 / 1 / 5 | 6 | 117s |  |
| Crypto_dev/Mod/OcspAia.cp | проверен | 46 / 4 / 10 | 8 | 160s |  |
| Crypto_dev/Mod/OcspAiaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OcspData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OsRandom.cp | проверен | 26 / 2 / 3 | 0 | 19s |  |
| Crypto_dev/Mod/PKCS1.cp | проверен | 40 / 2 / 3 | 0 | 1s |  |
| Crypto_dev/Mod/PKCS8.cp | проверен | 29 / 9 / 5 | 19 | 5s |  |
| Crypto_dev/Mod/PKCS8Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/PRF.cp | проверен | 28 / 2 / 2 | 1 | 1s |  |
| Crypto_dev/Mod/PSS.cp | проверен | 35 / 3 / 17 | 2 | 2s |  |
| Crypto_dev/Mod/RSA.cp | проверен | 17 / 0 / 8 | 0 | 6s |  |
| Crypto_dev/Mod/SHA512.cp | проверен | 69 / 3 / 12 | 2 | 28s |  |
| Crypto_dev/Mod/SLHDSA.cp | проверен | 50 / 9 / 15 | 22 | 50s |  |
| Crypto_dev/Mod/SLHDSAData.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Crypto_dev/Mod/SlhCerts.cp | проверен | 242 / 11 / 204 | 1 | 160s |  |
| Crypto_dev/Mod/TLS.cp | проверен | 33 / 2 / 7 | 0 | 23s |  |
| Crypto_dev/Mod/TLS13.cp | проверен | 135 / 2 / 4 | 0 | 20s |  |
| Crypto_dev/Mod/TLS13Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TLSServer.cp | проверен | 8 / 0 / 27 | 0 | 109s |  |
| Crypto_dev/Mod/TLSWeb.cp | проверен | 35 / 4 / 9 | 3 | 107s |  |
| Crypto_dev/Mod/Timing.cp | проверен | 29 / 1 / 9 | 0 | 13s |  |
| Crypto_dev/Mod/TlsMem.cp | проверен | 8 / 3 / 16 | 5 | 109s |  |
| Crypto_dev/Mod/TlsMlDsa.cp | проверен | 6 / 2 / 7 | 11 | 168s |  |
| Crypto_dev/Mod/TlsMlDsaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TlsPush.cp | проверен | 55 / 5 / 231 | 13 | 157s |  |
| Crypto_dev/Mod/TlsResume.cp | проверен | 51 / 5 / 106 | 44 | 155s |  |
| Crypto_dev/Mod/TlsSlh.cp | проверен | 2 / 1 / 2 | 8 | 71s |  |
| Crypto_dev/Mod/X25519.cp | проверен | 65 / 3 / 5 | 0 | 21s |  |
| Crypto_dev/Mod/X509.cp | проверен | 39 / 0 / 13 | 8 | 22s |  |
| Crypto_dev/Mod/X509Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Modern.cp | проверен | 7 / 0 / 10 | 0 | 2s |  |
| Crypto_dev/Mod/X509ModernData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Slh.cp | проверен | 65 / 9 / 13 | 2 | 44s |  |
| Crypto_dev/Mod/X509SlhData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/XMSS.cp | проверен | 383 / 29 / 85 | 8 | 349s |  |
| Crypto_dev/Mod/XMSSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Ctl/Mod/ADODB.cp | проверен | 0 / 0 / 0 | 370 | 93s |  |
| Ctl/Mod/Access9.cp | проверен | 0 / 0 / 0 | 3976 | 93s |  |
| Ctl/Mod/C.cp | заблокирован | field WinOleAut.EXCEPINFO.pfnDeferredFillIn has an unsupported type: unknown type 'EXCEPINFO' |  |  |  |
| Ctl/Mod/DAO36.cp | проверен | 0 / 0 / 0 | 544 | 93s |  |
| Ctl/Mod/Excel9.cp | проверен | 0 / 0 / 0 | 7110 | 96s |  |
| Ctl/Mod/Graph9.cp | проверен | 0 / 0 / 0 | 1066 | 94s |  |
| Ctl/Mod/MSForms.cp | проверен | 0 / 0 / 0 | 1446 | 95s |  |
| Ctl/Mod/Office.cp | проверен | 0 / 0 / 0 | 1401 | 92s |  |
| Ctl/Mod/OfficeBinder.cp | проверен | 0 / 0 / 0 | 76 | 94s |  |
| Ctl/Mod/Outlook9.cp | проверен | 0 / 0 / 0 | 1999 | 93s |  |
| Ctl/Mod/PowerPoint9.cp | проверен | 0 / 0 / 0 | 2525 | 93s |  |
| Ctl/Mod/StdType.cp | проверен | 0 / 0 / 0 | 11 | 97s |  |
| Ctl/Mod/T.cp | проверен | 5 / 3 / 10 | 149 | 95s |  |
| Ctl/Mod/VBIDE.cp | проверен | 0 / 0 / 0 | 259 | 93s |  |
| Ctl/Mod/Word9.cp | проверен | 0 / 0 / 0 | 5092 | 94s |  |
| Demo/Mod64/ExternalVariable.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Demo/Mod64/FixCFloatWin.cp | проверен | 14 / 2 / 7 | 3 | 122s |  |
| Demo/Mod64/FixCFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/FixCFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/MD5.cp | проверен | 18 / 4 / 70 | 2 | 132s | GUI |
| Demo/Mod64/Parameters.cp | проверен | 12 / 1 / 2 | 0 | 2s | GUI |
| Demo/ModActive/Ants.cp | проверен | 152 / 27 / 818 | 25 | 545s | GUI |
| Demo/ModActive/Barber.cp | проверен | 141 / 7 / 6 | 0 | 3s |  |
| Demo/ModActive/Boring.cp | проверен | 23 / 1 / 7 | 0 | 2s |  |
| Demo/ModActive/Buffer.cp | проверен | 80 / 4 / 5 | 0 | 3s |  |
| Demo/ModActive/Group.cp | проверен | 24 / 5 / 7 | 0 | 1s |  |
| Demo/ModActive/ModuleMonitor.cp | проверен | 106 / 4 / 9 | 0 | 3s |  |
| Demo/ModActive/Philo.cp | проверен | 40 / 3 / 9 | 0 | 3s |  |
| Demo/ModActive/PingPong.cp | проверен | 17 / 2 / 7 | 0 | 4s |  |
| Demo/ModActive/Pipeline.cp | проверен | 52 / 4 / 14 | 0 | 10s |  |
| Demo/ModActive/ReaderWriter.cp | проверен | 58 / 7 / 13 | 0 | 4s |  |
| Demo/ModActive/SelectTimeout.cp | проверен | 25 / 0 / 3 | 0 | 0s |  |
| Demo/ModActive/Sieve.cp | проверен | 20 / 2 / 8 | 0 | 3s |  |
| Demo/ModActive/Support.cp | проверен | 0 / 0 / 3 | 0 | 1s |  |
| Demo/ModActive/WorkerPool.cp | проверен | 37 / 2 / 8 | 0 | 5s |  |
| Demo_dev/Mod/Examples.cp | проверен | 6 / 0 / 3 | 0 | 1s |  |
| Demo_dev/Mod/Gui.cp | проверен | 91 / 7 / 12 | 0 | 5s |  |
| Dev/Mod/AlienTool.cp | проверен | 5 / 1 / 1 | 2 | 5s | GUI |
| Dev/Mod/Analyzer.cp | проверен | 24 / 10 / 21 | 54 | 156s | GUI |
| Dev/Mod/BootLinker.cp | проверен | 12 / 8 / 11 | 3 | 96s |  |
| Dev/Mod/Browser.cp | проверен | 33 / 11 / 5 | 52 | 120s | GUI |
| Dev/Mod/CPB.cp | проверен | 158 / 57 / 312 | 43 | 159s |  |
| Dev/Mod/CPC486.cp | проверен | 120 / 40 / 55 | 82 | 153s |  |
| Dev/Mod/CPCamd64.cp | проверен | 184 / 50 / 376 | 87 | 153s |  |
| Dev/Mod/CPE.cp | проверен | 93 / 41 / 301 | 37 | 154s |  |
| Dev/Mod/CPH.cp | проверен | 27 / 7 / 6 | 11 | 62s |  |
| Dev/Mod/CPL486.cp | проверен | 81 / 39 / 181 | 46 | 154s |  |
| Dev/Mod/CPLamd64.cp | проверен | 43 / 31 / 58 | 51 | 137s |  |
| Dev/Mod/CPM.cp | проверен | 63 / 65 / 291 | 19 | 154s | GUI |
| Dev/Mod/CPP.cp | проверен | 48 / 11 / 7 | 29 | 139s |  |
| Dev/Mod/CPS.cp | проверен | 3 / 0 / 3 | 3 | 4s |  |
| Dev/Mod/CPT.cp | проверен | 64 / 9 / 4 | 48 | 158s |  |
| Dev/Mod/CPUnwind.cp | проверен | 28 / 9 / 3 | 0 | 8s |  |
| Dev/Mod/CPV486.cp | проверен | 42 / 9 / 14 | 50 | 127s |  |
| Dev/Mod/CPVamd64.cp | проверен | 43 / 9 / 14 | 52 | 126s |  |
| Dev/Mod/Chmod__Fbsd.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Dev/Mod/Chmod__Lin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Nbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Obsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Cmds.cp | проверен | 27 / 2 / 1 | 5 | 85s | GUI |
| Dev/Mod/Commanders.cp | проверен | 26 / 2 / 18 | 72 | 125s | GUI |
| Dev/Mod/Compiler.cp | проверен | 2 / 0 / 17 | 26 | 156s | GUI |
| Dev/Mod/Compiler64.cp | проверен | 2 / 0 / 17 | 26 | 162s | GUI |
| Dev/Mod/Debug.cp | проверен | 17 / 3 / 23 | 95 | 157s | GUI |
| Dev/Mod/Decoder386.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Dev/Mod/Dependencies.cp | проверен | 81 / 14 / 129 | 113 | 153s | GUI |
| Dev/Mod/HeapSpy.cp | проверен | 9 / 5 / 3 | 55 | 12s | GUI |
| Dev/Mod/Inspector.cp | проверен | 15 / 2 / 3 | 24 | 37s | GUI |
| Dev/Mod/Librarian.cp | проверен | 6 / 3 / 3 | 3 | 11s |  |
| Dev/Mod/LinkChk.cp | проверен | 10 / 4 / 13 | 10 | 75s | GUI |
| Dev/Mod/Linker.cp | проверен | 53 / 33 / 38 | 31 | 154s |  |
| Dev/Mod/Linker1.cp | проверен | 0 / 0 / 1 | 11 | 12s |  |
| Dev/Mod/LnkBase.cp | проверен | 96 / 75 / 32 | 16 | 160s |  |
| Dev/Mod/LnkLoad.cp | проверен | 35 / 20 / 9 | 16 | 8s |  |
| Dev/Mod/LnkLoad64.cp | проверен | 44 / 20 / 7 | 17 | 24s |  |
| Dev/Mod/LnkResources.cp | проверен | 54 / 19 / 4 | 14 | 120s |  |
| Dev/Mod/LnkWriteElf.cp | проверен | 22 / 17 / 41 | 21 | 147s |  |
| Dev/Mod/LnkWriteElf64.cp | проверен | 23 / 7 / 309 | 1 | 154s |  |
| Dev/Mod/LnkWriteElfStatic.cp | проверен | 30 / 17 / 50 | 2 | 56s |  |
| Dev/Mod/LnkWritePe.cp | проверен | 36 / 16 / 41 | 14 | 161s |  |
| Dev/Mod/Markers.cp | проверен | 57 / 10 / 31 | 58 | 129s | GUI |
| Dev/Mod/ModMap.cp | проверен | 12 / 1 / 11 | 2 | 1s |  |
| Dev/Mod/MsgSpy.cp | проверен | 2 / 2 / 0 | 345 | 92s | GUI |
| Dev/Mod/Packer.cp | проверен | 23 / 6 / 23 | 9 | 154s | GUI |
| Dev/Mod/Profiler.cp | проверен | 33 / 48 / 92 | 12 | 537s | GUI |
| Dev/Mod/Profiler__Lin.cp | проверен | 0 / 1 / 1 | 8 | 1s |  |
| Dev/Mod/Profiler__Win.cp | проверен | 0 / 0 / 3 | 0 | 58s |  |
| Dev/Mod/RBrowser.cp | проверен | 20 / 10 / 32 | 16 | 115s | GUI |
| Dev/Mod/References.cp | проверен | 6 / 3 / 17 | 6 | 142s | GUI |
| Dev/Mod/Search.cp | проверен | 8 / 2 / 7 | 9 | 140s | GUI |
| Dev/Mod/Selectors.cp | проверен | 289 / 7 / 36 | 36 | 124s | GUI |
| Dev/Mod/SubTool.cp | проверен | 1 / 0 / 6 | 4 | 9s | GUI |
| Dev/Mod64/Compiler.cp | проверен | 0 / 0 / 0 | 0 | 0s | GUI |
| Dev/Mod64/HeapSpy.cp | проверен | 9 / 5 / 3 | 56 | 12s | GUI |
| Dev/Mod64/Profiler__Win.cp | заблокирован | `SIZE` записи в константе: раскладка записей CP не моделируется — SIZE of this type is not supported in a constant expression |  |  |  |
| Dev_dev/Mod/CCallVar.cp | проверен | 6 / 17 / 0 | 0 | 0s |  |
| Dev_dev/Mod/CFloat.cp | проверен | 0 / 0 / 0 | 8 | 0s |  |
| Dev_dev/Mod/Odc.cp | проверен | 126 / 24 / 155 | 27 | 154s | GUI |
| Dev_dev/Mod/OdcStdTest.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Dev_dev/Mod/OdcTest.cp | проверен | 131 / 3 / 88 | 8 | 155s | GUI |
| Dev_dev/Mod/OpenArr.cp | проверен | 32 / 0 / 0 | 22 | 24s |  |
| Dev_dev/Mod/ProfLin.cp | проверен | 24 / 5 / 18 | 9 | 21s |  |
| Dev_dev/Mod/ProfLinBench.cp | проверен | 10 / 0 / 10 | 1 | 124s |  |
| Dev_dev/Mod/ProfMap.cp | проверен | 5 / 0 / 3 | 0 | 6s |  |
| Dev_dev/Mod/PtrInit.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Dev_dev/Mod/PushInt.cp | проверен | 0 / 1 / 1 | 4 | 0s |  |
| Dev_dev/Mod/Select.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Dev_dev/Mod64/CFloatWin.cp | проверен | 0 / 0 / 0 | 5 | 0s |  |
| Dev_dev/Mod64/CFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Mod64/CFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Reject/TasksCtxCopy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksCtxVar.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksExclusiveCall.cp | проверен | 1 / 1 / 0 | 0 | 0s |  |
| Fbsd/Mod/Backends.cp | проверен | 40 / 21 / 64 | 17 | 154s | GUI |
| Fbsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 16s | GUI |
| Fbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Fbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Fbsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Fbsd/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 98s | GUI |
| Fbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Fbsd/Mod/Files.cp | проверен | 125 / 30 / 29 | 45 | 154s |  |
| Fbsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 18s | GUI |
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
| Fbsd/Mod/Init.cp | проверен | 3 / 1 / 1 | 3 | 64s | GUI |
| Fbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 13s |  |
| Fbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Fbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Kernel.cp | проверен | 46 / 12 / 27 | 14 | 20s |  |
| Fbsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Fbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Mechanisms.cp | проверен | 43 / 4 / 151 | 12 | 154s | GUI |
| Fbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/PackedFiles.cp | проверен | 99 / 36 / 23 | 17 | 87s |  |
| Fbsd/Mod/Ports.cp | проверен | 93 / 15 / 147 | 10 | 154s | GUI |
| Fbsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 40s | GUI |
| Fbsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 9s |  |
| Fbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fig/Mod/Basic.cp | проверен | 311 / 33 / 20 | 79 | 153s | GUI |
| Fig/Mod/Cmds.cp | проверен | 71 / 3 / 11 | 16 | 50s | GUI |
| Fig/Mod/Models.cp | проверен | 166 / 29 / 32 | 80 | 146s | GUI |
| Fig/Mod/Points.cp | проверен | 69 / 6 / 2 | 21 | 14s | GUI |
| Fig/Mod/Views.cp | проверен | 146 / 4 / 325 | 69 | 153s | GUI |
| Form/Mod/Cmds.cp | проверен | 57 / 5 / 39 | 14 | 154s | GUI |
| Form/Mod/Controllers.cp | проверен | 74 / 22 / 52 | 61 | 66s | GUI |
| Form/Mod/Gen.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Form/Mod/Models.cp | проверен | 151 / 26 / 24 | 10 | 87s | GUI |
| Form/Mod/Views.cp | проверен | 62 / 7 / 11 | 27 | 10s | GUI |
| Gl3d/Mod/Audio.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/AudioSynth.cp | проверен | 7 / 5 / 0 | 9 | 8s |  |
| Gl3d/Mod/Bench.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Gl3d/Mod/City0.cp | проверен | 11 / 24 / 7 | 17 | 69s |  |
| Gl3d/Mod/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Glf.cp | проверен | 0 / 0 / 0 | 20 | 0s |  |
| Gl3d/Mod/Glx.cp | проверен | 0 / 23 / 11 | 1 | 2s |  |
| Gl3d/Mod/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/Sdl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Test.cp | проверен | 8 / 1 / 1 | 3 | 0s |  |
| Gl3d/Mod/Win.cp | проверен | 40 / 24 / 15 | 7 | 18s |  |
| Gl3d/ModActive/City0Gui.cp | проверен | 6 / 2 / 12 | 10 | 89s |  |
| Gl3d/ModActive/Sky.cp | проверен | 5 / 0 / 2 | 5 | 0s |  |
| Gl3d/ModActive/Traffic.cp | проверен | 56 / 41 / 39 | 45 | 153s |  |
| Gl3d/ModActive/TrafficGui.cp | проверен | 0 / 0 / 0 | 38 | 52s |  |
| Gl3d/ModWin/Audio.cp | проверен | 7 / 1 / 1 | 9 | 95s |  |
| Gl3d/ModWin/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/Glf.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Gl3d/ModWin/Glx.cp | проверен | 0 / 5 / 2 | 3 | 74s |  |
| Gl3d/ModWin/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/ModWin/Sdl.cp | проверен | 0 / 0 / 0 | 1 | 9s |  |
| Gl3d/ModWin/Win.cp | проверен | 14 / 4 / 7 | 19 | 171s |  |
| Gl3d_dev/Mod/Audio.cp | проверен | 3 / 1 / 0 | 18 | 0s |  |
| Gl3d_dev/ModActive/Traffic.cp | проверен | 23 / 1 / 53 | 1 | 153s |  |
| Gl3d_dev/ModWin/Win.cp | заблокирован | процедура импорта `Win.Scancode` отброшена в заглушке (тип параметра) |  |  |  |
| Iface/Mod/Ifaces.cp | проверен | 19 / 2 / 4 | 0 | 112s |  |
| Json/Mod/Api.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Json/Mod/Base.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Json/Mod/Bench.cp | проверен | 9 / 1 / 5 | 3 | 2s |  |
| Json/Mod/Dom.cp | проверен | 40 / 6 / 118 | 17 | 136s |  |
| Json/Mod/Examples.cp | проверен | 23 / 2 / 10 | 8 | 133s |  |
| Json/Mod/Native.cp | проверен | 30 / 17 / 11 | 13 | 97s |  |
| Json/Mod/Test.cp | проверен | 9 / 1 / 5 | 3 | 1s |  |
| Json/Mod/TestDispatch.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Json/Mod/Write.cp | проверен | 92 / 25 / 8 | 24 | 4s |  |
| Kprobe_dev/Mod/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/B.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Db.cp | проверен | 176 / 185 / 22 | 15 | 174s |  |
| Kv/ModActive/Fault.cp | проверен | 210 / 40 / 6 | 0 | 20s |  |
| Kv/ModActive/Lin.cp | проверен | 12 / 5 / 3 | 2 | 1s |  |
| Kv/ModActive/Pages.cp | проверен | 133 / 31 / 85 | 0 | 170s |  |
| Kv/ModActive/Store.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Tree.cp | проверен | 177 / 44 / 410 | 24 | 157s |  |
| Kv_dev/Mod/Basic.cp | проверен | 55 / 4 / 44 | 6 | 8s |  |
| Kv_dev/Mod/Bench.cp | проверен | 59 / 4 / 34 | 0 | 40s |  |
| Kv_dev/Mod/Crash.cp | проверен | 22 / 1 / 24 | 2 | 33s |  |
| Kv_dev/Mod/Model.cp | проверен | 79 / 20 / 24 | 3 | 93s |  |
| Kv_dev/Mod/Tasks.cp | проверен | 41 / 7 / 36 | 6 | 15s |  |
| Kv_dev/Mod/Tree.cp | проверен | 32 / 1 / 152 | 2 | 154s |  |
| Lin/Mod/Backends.cp | проверен | 78 / 22 / 19 | 14 | 110s | GUI |
| Lin/Mod/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 9 | 2s | GUI |
| Lin/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Lin/Mod/Dates.cp | проверен | 11 / 0 / 8 | 2 | 0s |  |
| Lin/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 93s | GUI |
| Lin/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Lin/Mod/Fenv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/FileDrops.cp | проверен | 2 / 1 / 0 | 2 | 0s | GUI |
| Lin/Mod/Files.cp | проверен | 126 / 32 / 30 | 45 | 156s |  |
| Lin/Mod/Files64.cp | проверен | 98 / 26 / 26 | 44 | 157s |  |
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
| Lin/Mod/Gui.cp | проверен | 30 / 4 / 7 | 3 | 4s |  |
| Lin/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Init.cp | проверен | 3 / 1 / 1 | 3 | 48s | GUI |
| Lin/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 16s |  |
| Lin/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Lin/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Kernel.cp | проверен | 54 / 12 / 37 | 15 | 23s |  |
| Lin/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Lin/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Mechanisms.cp | проверен | 47 / 4 / 374 | 7 | 155s | GUI |
| Lin/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/PackedFiles.cp | проверен | 99 / 36 / 23 | 17 | 90s |  |
| Lin/Mod/Ports.cp | проверен | 78 / 11 / 11 | 22 | 101s | GUI |
| Lin/Mod/PrintPorts.cp | проверен | 79 / 20 / 14 | 8 | 30s | GUI |
| Lin/Mod/Printers.cp | проверен | 22 / 3 / 47 | 12 | 166s | GUI |
| Lin/Mod/RastersPng.cp | проверен | 45 / 7 / 12 | 5 | 27s | GUI |
| Lin/Mod/Registry.cp | проверен | 4 / 1 / 1 | 13 | 10s |  |
| Lin/Mod/Rt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Backends.cp | проверен | 78 / 22 / 19 | 14 | 119s | GUI |
| Lin/Mod64/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Files.cp | проверен | 124 / 31 / 30 | 47 | 152s |  |
| Lin/Mod64/Files64.cp | проверен | 98 / 28 / 24 | 44 | 155s |  |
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
| Lin/Mod64/Kernel.cp | проверен | 63 / 14 / 36 | 17 | 24s |  |
| Lin/Mod64/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64Active/Kernel.cp | проверен | 66 / 30 / 43 | 24 | 30s |  |
| Lin/Mod64Active/Os.cp | проверен | 18 / 0 / 13 | 22 | 2s |  |
| Lin/ModActive/Console.cp | проверен | 59 / 29 / 6 | 12 | 11s |  |
| Lin/ModActive/Init.cp | проверен | 3 / 1 / 1 | 3 | 49s | GUI |
| Lin/ModActive/Kernel.cp | проверен | 57 / 28 / 44 | 22 | 22s |  |
| Lin/ModActive/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/ModActive/Os.cp | проверен | 18 / 0 / 13 | 22 | 3s |  |
| Lin/ModActive/Pace.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/ModActive/Threads.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin_dev/Mod/Files.cp | проверен | 36 / 2 / 6 | 9 | 2s |  |
| Lin_dev/Mod/ForeignNew.cp | проверен | 11 / 0 / 0 | 3 | 1s |  |
| Lin_dev/Mod/TrapChain.cp | проверен | 0 / 12 / 0 | 1 | 2s |  |
| Lin_dev/Mod/WaylandProbe.cp | проверен | 0 / 0 / 1 | 4 | 1s | GUI |
| Mdi/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 6s |  |
| Mdi/Mod/Init.cp | проверен | 0 / 0 / 0 | 2 | 16s |  |
| Mdi/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Mdi/Mod/Menus.cp | проверен | 0 / 2 / 0 | 61 | 112s | GUI |
| Mdi/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 22s | GUI |
| Mdi/Mod64/Config.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Mdi/Mod64/Init.cp | проверен | 0 / 0 / 0 | 2 | 16s |  |
| Mdi/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 6s |  |
| Mdi/Mod64/Menus.cp | проверен | 0 / 2 / 0 | 61 | 109s | GUI |
| Mdi/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 29s | GUI |
| Nbsd/Mod/Backends.cp | проверен | 32 / 19 / 74 | 17 | 154s | GUI |
| Nbsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 16s | GUI |
| Nbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 1s |  |
| Nbsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Nbsd/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 100s | GUI |
| Nbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 1s |  |
| Nbsd/Mod/Files.cp | проверен | 125 / 32 / 27 | 45 | 156s |  |
| Nbsd/Mod/Files64.cp | проверен | 86 / 21 / 23 | 44 | 80s |  |
| Nbsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 18s | GUI |
| Nbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 2s |  |
| Nbsd/Mod/Init.cp | проверен | 3 / 1 / 1 | 3 | 63s | GUI |
| Nbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 13s |  |
| Nbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Nbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Kernel.cp | проверен | 44 / 12 / 29 | 14 | 22s |  |
| Nbsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 0s |  |
| Nbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 1s |  |
| Nbsd/Mod/Mechanisms.cp | проверен | 44 / 4 / 150 | 12 | 154s | GUI |
| Nbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/PackedFiles.cp | проверен | 99 / 36 / 23 | 17 | 84s |  |
| Nbsd/Mod/Ports.cp | проверен | 106 / 23 / 126 | 10 | 153s | GUI |
| Nbsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 41s | GUI |
| Nbsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 10s |  |
| Nbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Backends.cp | проверен | 32 / 19 / 74 | 17 | 155s | GUI |
| Obsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 15s | GUI |
| Obsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Obsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 1s |  |
| Obsd/Mod/Dialog.cp | проверен | 47 / 2 / 2 | 21 | 98s | GUI |
| Obsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Env.cp | проверен | 15 / 7 / 2 | 2 | 0s |  |
| Obsd/Mod/Files.cp | проверен | 125 / 31 / 28 | 45 | 155s |  |
| Obsd/Mod/Files64.cp | проверен | 86 / 21 / 23 | 44 | 85s |  |
| Obsd/Mod/Fonts.cp | проверен | 23 / 6 / 9 | 16 | 17s | GUI |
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
| Obsd/Mod/Init.cp | проверен | 3 / 1 / 1 | 3 | 64s | GUI |
| Obsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 15s |  |
| Obsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Kernel.cp | проверен | 44 / 12 / 29 | 15 | 13s |  |
| Obsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Obsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Mechanisms.cp | проверен | 43 / 13 / 142 | 12 | 153s | GUI |
| Obsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/PackedFiles.cp | проверен | 99 / 36 / 23 | 17 | 87s |  |
| Obsd/Mod/Ports.cp | проверен | 143 / 33 / 79 | 10 | 153s | GUI |
| Obsd/Mod/RastersPng.cp | проверен | 41 / 7 / 12 | 5 | 40s | GUI |
| Obsd/Mod/Registry.cp | проверен | 3 / 1 / 1 | 13 | 10s |  |
| Obsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obx/Mod/Actions.cp | проверен | 0 / 0 / 0 | 3 | 1s | GUI |
| Obx/Mod/Address0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Address1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Address2.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ascii.cp | проверен | 43 / 12 / 7 | 3 | 71s | GUI |
| Obx/Mod/BlackBox.cp | проверен | 325 / 23 / 7 | 39 | 50s | GUI |
| Obx/Mod/Buttons.cp | проверен | 185 / 3 / 30 | 21 | 153s | GUI |
| Obx/Mod/Calc.cp | проверен | 94 / 27 / 625 | 33 | 156s | GUI |
| Obx/Mod/Caps.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Cas0.cp | проверен | 20 / 4 / 12 | 0 | 1s |  |
| Obx/Mod/Cas1.cp | проверен | 7 / 1 / 1 | 3 | 1s |  |
| Obx/Mod/Cas2.cp | проверен | 14 / 5 / 18 | 0 | 1s |  |
| Obx/Mod/Comparables.cp | проверен | 0 / 0 / 20 | 0 | 1s |  |
| Obx/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ContIter.cp | проверен | 5 / 0 / 1 | 0 | 1s | GUI |
| Obx/Mod/ControlShifter.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Controls.cp | проверен | 76 / 3 / 0 | 1 | 5s | GUI |
| Obx/Mod/Conv.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Count0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Count1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ctrls.cp | проверен | 27 / 5 / 168 | 40 | 153s | GUI |
| Obx/Mod/Cubes.cp | проверен | 257 / 1 / 311 | 0 | 154s | GUI |
| Obx/Mod/Db.cp | проверен | 7 / 0 / 1 | 2 | 8s | GUI |
| Obx/Mod/Dialog.cp | проверен | 4 / 8 / 9 | 0 | 34s |  |
| Obx/Mod/Fact.cp | проверен | 13 / 1 / 14 | 1 | 9s | GUI |
| Obx/Mod/FileTree.cp | проверен | 5 / 2 / 33 | 2 | 98s | GUI |
| Obx/Mod/FldCtrls.cp | проверен | 410 / 12 / 648 | 27 | 153s | GUI |
| Obx/Mod/Graphs.cp | проверен | 199 / 5 / 15 | 27 | 42s | GUI |
| Obx/Mod/Hello0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Hello1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/LabelLister.cp | проверен | 4 / 0 / 3 | 0 | 4s | GUI |
| Obx/Mod/Lines.cp | проверен | 69 / 12 / 4 | 38 | 94s | GUI |
| Obx/Mod/Links.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Lookup0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Lookup1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/MMerge.cp | проверен | 1 / 1 / 14 | 5 | 120s | GUI |
| Obx/Mod/Omosi.cp | проверен | 234 / 34 / 56 | 49 | 125s | GUI |
| Obx/Mod/Open0.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Open1.cp | проверен | 0 / 0 / 0 | 3 | 3s | GUI |
| Obx/Mod/Orders.cp | проверен | 58 / 15 / 22 | 4 | 128s | GUI |
| Obx/Mod/PDBRep0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep2.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/PDBRep3.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/PDBRep4.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ParCmd.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Patterns.cp | проверен | 125 / 1 / 8 | 0 | 3s | GUI |
| Obx/Mod/PhoneDB.cp | проверен | 12 / 1 / 0 | 0 | 0s |  |
| Obx/Mod/PhoneUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/PhoneUI1.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Pi.cp | проверен | 2 / 0 / 6 | 0 | 1s |  |
| Obx/Mod/Points.cp | проверен | 219 / 26 / 15 | 0 | 4s |  |
| Obx/Mod/Printables.cp | проверен | 0 / 0 / 8 | 0 | 1s |  |
| Obx/Mod/Random.cp | проверен | 3 / 1 / 0 | 0 | 0s |  |
| Obx/Mod/RatCalc.cp | проверен | 38 / 2 / 59 | 12 | 153s | GUI |
| Obx/Mod/Sample.cp | проверен | 3 / 3 / 0 | 0 | 0s |  |
| Obx/Mod/Scroll.cp | проверен | 1661 / 9 / 54 | 0 | 106s | GUI |
| Obx/Mod/Stores.cp | проверен | 55 / 4 / 17 | 0 | 7s |  |
| Obx/Mod/Sun.cp | проверен | 65 / 30 / 0 | 6 | 3s |  |
| Obx/Mod/TabViews.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Obx/Mod/Tabs.cp | проверен | 3 / 2 / 6 | 1 | 2s | GUI |
| Obx/Mod/Tickers.cp | проверен | 203 / 7 / 37 | 0 | 34s | GUI |
| Obx/Mod/Trap.cp | проверен | 0 / 0 / 2 | 0 | 0s | GUI |
| Obx/Mod/Twins.cp | проверен | 861 / 62 / 56 | 0 | 143s | GUI |
| Obx/Mod/UnitConv.cp | проверен | 0 / 3 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views0.cp | проверен | 0 / 1 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views1.cp | проверен | 44 / 1 / 0 | 0 | 2s | GUI |
| Obx/Mod/Views10.cp | проверен | 284 / 4 / 0 | 0 | 6s | GUI |
| Obx/Mod/Views11.cp | проверен | 294 / 5 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views12.cp | проверен | 321 / 8 / 1 | 0 | 8s | GUI |
| Obx/Mod/Views13.cp | проверен | 86 / 10 / 1 | 23 | 2s | GUI |
| Obx/Mod/Views14.cp | проверен | 176 / 12 / 2 | 3 | 8s | GUI |
| Obx/Mod/Views2.cp | проверен | 154 / 1 / 0 | 0 | 5s | GUI |
| Obx/Mod/Views3.cp | проверен | 176 / 1 / 0 | 0 | 5s | GUI |
| Obx/Mod/Views4.cp | проверен | 253 / 1 / 0 | 0 | 8s | GUI |
| Obx/Mod/Views5.cp | проверен | 915 / 6 / 69 | 0 | 153s | GUI |
| Obx/Mod/Views6.cp | проверен | 951 / 6 / 200 | 0 | 154s | GUI |
| Obx/Mod/Visitor.cp | проверен | 20 / 11 / 0 | 0 | 1s |  |
| Obx/Mod/Wrappers.cp | проверен | 94 / 3 / 0 | 1 | 20s | GUI |
| Obx/Mod64Active/Actor12.cp | проверен | 13 / 5 / 5 | 0 | 4s |  |
| Obx/Mod64Active/Actor13.cp | проверен | 35 / 1 / 4 | 0 | 1s |  |
| Obx/Mod64Active/Actor14.cp | проверен | 146 / 11 / 5 | 0 | 5s |  |
| Obx/Mod64Active/Actor15.cp | проверен | 54 / 9 / 46 | 27 | 31s |  |
| Obx/Mod64Active/Actor16.cp | проверен | 249 / 106 / 1396 | 460 | 157s |  |
| Obx/Mod64Active/Ants.cp | проверен | 23 / 6 / 1208 | 3 | 559s |  |
| Obx/Mod64Active/AntsNode.cp | проверен | 44 / 14 / 41 | 20 | 154s |  |
| Obx/Mod64Active/AntsView.cp | проверен | 44 / 14 / 14 | 35 | 171s | GUI |
| Obx/Mod64Active/Bank0.cp | проверен | 8 / 0 / 7 | 0 | 1s |  |
| Obx/Mod64Active/Bank1.cp | проверен | 39 / 11 / 3 | 0 | 3s |  |
| Obx/Mod64Active/Bank2.cp | проверен | 43 / 7 / 18 | 0 | 2s |  |
| Obx/Mod64Active/Bank3.cp | проверен | 30 / 4 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Bank4.cp | проверен | 6 / 0 / 0 | 5 | 0s |  |
| Obx/Mod64Active/Bank5.cp | проверен | 54 / 2 / 15 | 0 | 9s |  |
| Obx/Mod64Active/Bank6.cp | проверен | 19 / 0 / 12 | 0 | 7s |  |
| Obx/Mod64Active/BankCtx.cp | проверен | 89 / 4 / 6 | 0 | 2s |  |
| Obx/Mod64Active/BufCtx.cp | проверен | 315 / 7 / 28 | 0 | 14s |  |
| Obx/Mod64Active/Chan0.cp | проверен | 14 / 2 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Chan1.cp | проверен | 20 / 2 / 6 | 0 | 2s |  |
| Obx/Mod64Active/Chan2.cp | проверен | 5 / 2 / 8 | 0 | 1s |  |
| Obx/Mod64Active/City.cp | проверен | 2 / 15 / 549 | 256 | 160s |  |
| Obx/Mod64Active/CityMap.cp | проверен | 53 / 21 / 277 | 3 | 154s |  |
| Obx/Mod64Active/CityView.cp | проверен | 27 / 5 / 5 | 41 | 97s | GUI |
| Obx/Mod64Active/Computon.cp | проверен | 11 / 1 / 3 | 0 | 1s |  |
| Obx/Mod64Active/DownChan.cp | проверен | 50 / 0 / 9 | 0 | 4s |  |
| Obx/Mod64Active/DownCtx.cp | проверен | 92 / 1 / 9 | 0 | 3s |  |
| Obx/Mod64Active/Event0.cp | проверен | 37 / 2 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Event1.cp | проверен | 92 / 17 / 14 | 0 | 11s |  |
| Obx/Mod64Active/Event2.cp | проверен | 44 / 5 / 12 | 0 | 5s |  |
| Obx/Mod64Active/Event3.cp | проверен | 53 / 4 / 6 | 0 | 3s |  |
| Obx/Mod64Active/Event4.cp | проверен | 29 / 1 / 5 | 0 | 2s |  |
| Obx/Mod64Active/Event5.cp | проверен | 112 / 30 / 61 | 0 | 108s |  |
| Obx/Mod64Active/File.cp | проверен | 6 / 3 / 0 | 4 | 0s |  |
| Obx/Mod64Active/Kv0.cp | проверен | 0 / 1 / 2 | 2 | 0s |  |
| Obx/Mod64Active/Kv1.cp | проверен | 58 / 10 / 9 | 2 | 159s |  |
| Obx/Mod64Active/Kv2.cp | проверен | 0 / 0 / 3 | 4 | 0s |  |
| Obx/Mod64Active/Life.cp | проверен | 18 / 16 / 115 | 59 | 153s |  |
| Obx/Mod64Active/LifeView.cp | проверен | 130 / 0 / 11 | 4 | 105s | GUI |
| Obx/Mod64Active/Once.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Obx/Mod64Active/PipeCtx.cp | проверен | 54 / 2 / 13 | 0 | 6s |  |
| Obx/Mod64Active/Proto0.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Restart.cp | проверен | 8 / 1 / 5 | 1 | 2s |  |
| Obx/Mod64Active/Select0.cp | проверен | 11 / 0 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Stm0.cp | проверен | 5 / 0 / 0 | 3 | 0s |  |
| Obx/Mod64Active/Stm1.cp | проверен | 0 / 0 / 2 | 3 | 0s |  |
| Obx/Mod64Active/Stm2.cp | проверен | 4 / 0 / 2 | 4 | 0s |  |
| Obx/Mod64Active/Tasks0.cp | проверен | 3 / 1 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks1.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks2.cp | проверен | 120 / 7 / 6 | 0 | 3s |  |
| Obx/Mod64Active/Tasks3.cp | проверен | 15 / 0 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Tasks4.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod64Active/Traffic.cp | проверен | 19 / 11 / 1651 | 90 | 578s |  |
| Obx/Mod64Active/TrafficBld.cp | проверен | 55 / 14 / 104 | 0 | 74s |  |
| Obx/Mod64Active/TrafficBus.cp | проверен | 20 / 18 / 0 | 3 | 1s |  |
| Obx/Mod64Active/TrafficCity.cp | проверен | 10 / 13 / 47 | 32 | 570s |  |
| Obx/Mod64Active/TrafficDem.cp | проверен | 53 / 16 / 15 | 1 | 35s |  |
| Obx/Mod64Active/TrafficLc.cp | проверен | 33 / 17 / 47 | 0 | 81s |  |
| Obx/Mod64Active/TrafficMap.cp | проверен | 140 / 30 / 401 | 4 | 155s |  |
| Obx/Mod64Active/TrafficPed.cp | проверен | 133 / 105 / 9 | 10 | 117s |  |
| Obx/Mod64Active/TrafficView.cp | проверен | 171 / 19 / 10 | 6 | 153s | GUI |
| Obx/Mod64Active/WebApp.cp | проверен | 52 / 8 / 53 | 0 | 13s |  |
| Obx/Mod64Active/WebElm.cp | проверен | 339 / 8 / 9 | 1 | 10s |  |
| Obx/Mod64Active/WebForm.cp | проверен | 51 / 0 / 3 | 0 | 6s |  |
| Obx/Mod64Active/WebFormWin.cp | проверен | 52 / 17 / 9 | 13 | 56s | GUI |
| Obx/Mod64Active/WebMulti.cp | проверен | 109 / 6 / 5 | 1 | 26s |  |
| Obx/Mod64Active/Work0.cp | проверен | 0 / 0 / 2 | 1 | 1s |  |
| Obx_dev/Mod/Ifaces.cp | проверен | 35 / 28 / 3 | 0 | 1s |  |
| Obx_dev/Mod/IfacesUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Obx_dev/Mod/Sun.cp | проверен | 0 / 2 / 0 | 11 | 0s |  |
| Obx_dev/Mod/Visitor.cp | проверен | 27 / 14 / 1 | 0 | 1s |  |
| Obx_dev/Mod64/Ants.cp | проверен | 14 / 0 / 47 | 31 | 153s |  |
| Obx_dev/Mod64/AntsGui.cp | проверен | 3 / 0 / 1 | 7 | 1s |  |
| Obx_dev/Mod64/City.cp | проверен | 1 / 8 / 18 | 22 | 108s |  |
| Obx_dev/Mod64/CityFile.cp | проверен | 0 / 0 / 5 | 0 | 1s |  |
| Obx_dev/Mod64/CityGui.cp | проверен | 0 / 0 / 3 | 3 | 2s |  |
| Obx_dev/Mod64/CityMap.cp | проверен | 45 / 27 / 79 | 16 | 153s |  |
| Obx_dev/Mod64/CitySnap.cp | проверен | 10 / 18 / 74 | 7 | 153s |  |
| Obx_dev/Mod64/Events.cp | проверен | 9 / 0 / 0 | 0 | 0s |  |
| Obx_dev/Mod64/Life.cp | проверен | 38 / 5 / 49 | 8 | 154s |  |
| Obx_dev/Mod64/LifeFile.cp | проверен | 3 / 0 / 3 | 0 | 3s |  |
| Obx_dev/Mod64/LifeGui.cp | проверен | 0 / 0 / 1 | 2 | 1s |  |
| Obx_dev/Mod64/LifeNet.cp | проверен | 9 / 4 / 16 | 8 | 116s |  |
| Obx_dev/Mod64/LifeSnap.cp | проверен | 3 / 2 / 0 | 5 | 98s |  |
| Obx_dev/Mod64/Traffic.cp | проверен | 48 / 2 / 118 | 46 | 154s |  |
| Obx_dev/Mod64/TrafficCity.cp | проверен | 10 / 2 / 20 | 6 | 79s |  |
| Obx_dev/Mod64/TrafficCityFile.cp | проверен | 0 / 0 / 6 | 0 | 0s |  |
| Obx_dev/Mod64/TrafficGui.cp | проверен | 0 / 0 / 1 | 2 | 1s |  |
| Obx_dev/Mod64/TrafficTransit.cp | проверен | 52 / 4 / 104 | 20 | 154s |  |
| Obx_dev/Mod64/WebApp.cp | проверен | 11 / 5 / 19 | 3 | 109s |  |
| Obx_dev/Mod64/WebElm.cp | проверен | 9 / 5 / 78 | 3 | 154s |  |
| Obx_dev/Mod64/WebForm.cp | проверен | 9 / 5 / 78 | 5 | 154s |  |
| Obx_dev/Mod64/WebFormWin.cp | проверен | 23 / 1 / 24 | 0 | 17s | GUI |
| Obx_dev/Mod64/WebMulti.cp | проверен | 9 / 5 / 78 | 5 | 153s |  |
| Ole/Mod/Client.cp | проверен | 9 / 2 / 4 | 139 | 157s | GUI |
| Ole/Mod/Data.cp | проверен | 0 / 0 / 0 | 64 | 93s | GUI |
| Ole/Mod/Server.cp | проверен | 0 / 0 / 0 | 120 | 94s | GUI |
| Ole/Mod/Storage.cp | проверен | 13 / 1 / 6 | 29 | 161s | GUI |
| Ole/Mod/Views.cp | проверен | 0 / 1 / 0 | 4 | 81s | GUI |
| Ole/Mod/Windows.cp | проверен | 1 / 4 / 0 | 0 | 16s | GUI |
| Paket/Mod/Controller.cp | проверен | 2 / 0 / 3 | 2 | 3s | GUI |
| Paket/Mod/Decode.cp | проверен | 2 / 0 / 1 | 2 | 13s | GUI |
| Paket/Mod/Feed.cp | проверен | 4 / 0 / 2 | 0 | 1s |  |
| Paket/Mod/Files.cp | проверен | 6 / 1 / 4 | 3 | 9s | GUI |
| Paket/Mod/Http.cp | проверен | 117 / 8 / 5 | 7 | 98s | GUI |
| Paket/Mod/Model.cp | проверен | 9 / 5 / 2 | 1 | 1s |  |
| Paket/Mod/Reader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Paket/Mod/View.cp | проверен | 6 / 1 / 1 | 3 | 52s | GUI |
| Raft/ModActive/Core.cp | проверен | 204 / 51 / 881 | 25 | 153s |  |
| Raft/ModActive/KvStorage.cp | проверен | 126 / 23 / 161 | 2 | 161s |  |
| Raft/ModActive/Sm.cp | проверен | 32 / 14 / 4 | 5 | 1s |  |
| Raft/ModActive/Storage.cp | проверен | 67 / 11 / 3 | 0 | 4s |  |
| Raft/ModActive/VLog.cp | проверен | 126 / 35 / 40 | 7 | 579s |  |
| Raft/ModActive/VMembers.cp | проверен | 113 / 28 / 290 | 20 | 586s |  |
| Raft/ModActive/VNode.cp | проверен | 207 / 34 / 110 | 32 | 155s |  |
| Raft/ModActive/VNodeTcp.cp | проверен | 184 / 29 / 64 | 40 | 153s |  |
| Raft/ModActive/VStore.cp | проверен | 562 / 22 / 20 | 0 | 112s |  |
| Raft_dev/Mod/Bench.cp | проверен | 21 / 5 / 6 | 7 | 104s |  |
| Raft_dev/Mod/Sim.cp | проверен | 167 / 26 / 175 | 117 | 153s |  |
| Raft_dev/Mod/VMembers.cp | проверен | 35 / 2 / 141 | 11 | 157s |  |
| Raft_dev/Mod/VNet.cp | проверен | 16 / 12 / 1 | 12 | 21s |  |
| Raft_dev/Mod/VNode.cp | проверен | 452 / 15 / 0 | 25 | 116s |  |
| Raft_dev/Mod/VNodeTcp.cp | проверен | 63 / 13 / 3 | 109 | 107s |  |
| Raft_dev/Mod/VPort.cp | проверен | 388 / 14 / 7 | 22 | 130s |  |
| Raft_dev/Mod/VSim.cp | проверен | 543 / 16 / 21 | 51 | 154s |  |
| Robust/Mod64Active/Parallel.cp | проверен | 6 / 3 / 2 | 0 | 1s |  |
| Robust_dev/Mod64/Client.cp | проверен | 38 / 4 / 5 | 0 | 3s |  |
| Robust_dev/Mod64/Parallel.cp | проверен | 10 / 0 / 10 | 0 | 2s |  |
| Sql/Mod/Browser.cp | проверен | 1 / 1 / 0 | 4 | 2s | GUI |
| Sql/Mod/Controls.cp | проверен | 161 / 15 / 204 | 165 | 154s | GUI |
| Sql/Mod/DB.cp | проверен | 74 / 27 / 80 | 119 | 158s |  |
| Sql/Mod/Drivers.cp | проверен | 32 / 6 / 5 | 0 | 56s |  |
| Sql/Mod/ObxDB.cp | проверен | 42 / 10 / 19 | 0 | 6s |  |
| Sql/Mod/ObxExt.cp | проверен | 1 / 4 / 12 | 0 | 0s |  |
| Sql/Mod/ObxGen.cp | проверен | 54 / 9 / 20 | 0 | 57s | GUI |
| Sql/Mod/ObxInit.cp | проверен | 42 / 0 / 0 | 0 | 1s |  |
| Sql/Mod/ObxNets.cp | проверен | 76 / 6 / 19 | 0 | 106s |  |
| Sql/Mod/ObxTab.cp | проверен | 15 / 0 / 3 | 2 | 3s | GUI |
| Sql/Mod/ObxUI.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Sql/Mod/ObxViews.cp | проверен | 21 / 15 / 11 | 44 | 149s | GUI |
| Std/Mod/Api.cp | проверен | 34 / 5 / 101 | 6 | 153s | GUI |
| Std/Mod/CFrames.cp | проверен | 19 / 8 / 0 | 0 | 2s | GUI |
| Std/Mod/Clocks.cp | проверен | 64 / 3 / 40 | 2 | 62s | GUI |
| Std/Mod/Cmds.cp | проверен | 84 / 8 / 112 | 64 | 155s | GUI |
| Std/Mod/Coder.cp | проверен | 14 / 2 / 8 | 39 | 125s | GUI |
| Std/Mod/ColorDialog.cp | проверен | 45 / 19 / 0 | 25 | 79s | GUI |
| Std/Mod/Config.cp | проверен | 5 / 0 / 3 | 2 | 12s | GUI |
| Std/Mod/Debug.cp | проверен | 18 / 3 / 11 | 17 | 90s | GUI |
| Std/Mod/Dialog.cp | проверен | 50 / 15 / 161 | 7 | 153s | GUI |
| Std/Mod/Documents.cp | проверен | 114 / 15 / 846 | 224 | 153s | GUI |
| Std/Mod/FilesBrowser.cp | проверен | 220 / 17 / 42 | 142 | 154s | GUI |
| Std/Mod/Folds.cp | проверен | 11 / 6 / 17 | 88 | 119s | GUI |
| Std/Mod/Grids.cp | проверен | 16 / 10 / 349 | 275 | 177s | GUI |
| Std/Mod/Headers.cp | проверен | 220 / 12 / 21 | 23 | 153s | GUI |
| Std/Mod/Inflate.cp | проверен | 256 / 14 / 12 | 15 | 14s |  |
| Std/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Std/Mod/Links.cp | проверен | 26 / 3 / 221 | 122 | 157s | GUI |
| Std/Mod/Loader.cp | проверен | 51 / 7 / 72 | 11 | 153s |  |
| Std/Mod/Log.cp | проверен | 2 / 2 / 22 | 28 | 41s | GUI |
| Std/Mod/MenuTool.cp | проверен | 7 / 2 / 7 | 9 | 73s | GUI |
| Std/Mod/Menus.cp | проверен | 40 / 16 / 16 | 173 | 135s | GUI |
| Std/Mod/Pictures.cp | проверен | 295 / 8 / 2 | 5 | 27s | GUI |
| Std/Mod/Rasters.cp | проверен | 0 / 0 / 244 | 17 | 175s | GUI |
| Std/Mod/RastersPng.cp | проверен | 98 / 15 / 8 | 5 | 117s | GUI |
| Std/Mod/Registry.cp | проверен | 8 / 0 / 0 | 0 | 0s |  |
| Std/Mod/Scrollbars.cp | проверен | 216 / 51 / 697 | 45 | 535s | GUI |
| Std/Mod/Scrollers.cp | проверен | 388 / 36 / 217 | 91 | 153s | GUI |
| Std/Mod/Stamps.cp | проверен | 36 / 8 / 15 | 65 | 158s | GUI |
| Std/Mod/StdCFrames.cp | проверен | 34 / 2 / 476 | 34062 | 155s | GUI |
| Std/Mod/TabFrames.cp | проверен | 301 / 57 / 118 | 57 | 154s | GUI |
| Std/Mod/TabViews.cp | проверен | 138 / 15 / 3 | 81 | 122s | GUI |
| Std/Mod/Tables.cp | проверен | 187 / 27 / 101 | 94 | 153s | GUI |
| Std/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 11 | 5s | GUI |
| Std/Mod/Tiles.cp | проверен | 3 / 3 / 3 | 130 | 152s | GUI |
| Std/Mod/ViewSizer.cp | проверен | 1 / 5 / 2 | 6 | 3s | GUI |
| Std/Mod/Windows.cp | проверен | 18 / 4 / 286 | 368 | 155s | GUI |
| Std/Mod64/Loader.cp | проверен | 51 / 6 / 18 | 12 | 38s |  |
| System/Mod/Console.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| System/Mod/Containers.cp | проверен | 290 / 5 / 9 | 106 | 133s | GUI |
| System/Mod/Controllers.cp | проверен | 80 / 1 / 45 | 31 | 101s | GUI |
| System/Mod/Controls.cp | проверен | 40 / 10 / 56 | 104218 | 153s | GUI |
| System/Mod/Converters.cp | проверен | 17 / 1 / 5 | 1 | 58s |  |
| System/Mod/Dates.cp | проверен | 31 / 25 / 13 | 0 | 89s |  |
| System/Mod/Dialog.cp | проверен | 14 / 4 / 10 | 156 | 153s | GUI |
| System/Mod/Documents.cp | проверен | 112 / 20 / 975 | 134 | 154s | GUI |
| System/Mod/Files.cp | проверен | 4 / 1 / 0 | 0 | 0s |  |
| System/Mod/Files64.cp | проверен | 4 / 1 / 0 | 0 | 0s |  |
| System/Mod/Fonts.cp | проверен | 6 / 1 / 0 | 0 | 0s |  |
| System/Mod/In.cp | проверен | 2 / 1 / 0 | 3 | 1s | GUI |
| System/Mod/Int64.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| System/Mod/Integers.cp | проверен | 116 / 101 / 186 | 32 | 158s |  |
| System/Mod/Kernel.cp | проверен | 189 / 18 / 29 | 120 | 111s |  |
| System/Mod/Librarian.cp | проверен | 5 / 5 / 2 | 2 | 3s |  |
| System/Mod/Log.cp | проверен | 18 / 0 / 0 | 1 | 1s |  |
| System/Mod/Loop.cp | проверен | 2 / 1 / 8 | 0 | 23s |  |
| System/Mod/Math.cp | проверен | 13 / 0 / 1 | 9 | 0s |  |
| System/Mod/Mechanisms.cp | проверен | 0 / 5 / 0 | 3 | 0s | GUI |
| System/Mod/Meta.cp | проверен | 30 / 13 / 23 | 136 | 21s |  |
| System/Mod/Models.cp | проверен | 78 / 0 / 32 | 2 | 5s | GUI |
| System/Mod/Ports.cp | проверен | 153 / 94 / 31 | 1 | 4s | GUI |
| System/Mod/Printers.cp | проверен | 13 / 0 / 0 | 0 | 1s | GUI |
| System/Mod/Printing.cp | проверен | 17 / 3 / 13 | 6 | 15s | GUI |
| System/Mod/Properties.cp | проверен | 49 / 9 / 1 | 6 | 9s | GUI |
| System/Mod/SMath.cp | проверен | 13 / 0 / 1 | 7 | 0s |  |
| System/Mod/Sequencers.cp | проверен | 11 / 1 / 3 | 0 | 5s |  |
| System/Mod/Services.cp | проверен | 284 / 6 / 1554 | 174 | 156s |  |
| System/Mod/Stores.cp | проверен | 95 / 12 / 279 | 28 | 159s |  |
| System/Mod/Stores64.cp | проверен | 20 / 30 / 12 | 31 | 6s |  |
| System/Mod/Strings.cp | проверен | 183 / 19 / 495 | 5 | 154s |  |
| System/Mod/Utf.cp | проверен | 35 / 1 / 1 | 1 | 1s |  |
| System/Mod/Views.cp | проверен | 145 / 19 / 296 | 121 | 153s | GUI |
| System/Mod/Windows.cp | проверен | 163 / 13 / 217 | 258 | 153s | GUI |
| System/Mod64/Int64.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| System/Mod64/Kernel.cp | проверен | 160 / 20 / 23 | 128 | 110s |  |
| System/Mod64/Kernel64.cp | проверен | 0 / 1 / 0 | 5 | 3s |  |
| System/Mod64/Math.cp | проверен | 15 / 1 / 1 | 9 | 0s |  |
| System/Mod64/Stores64.cp | проверен | 20 / 30 / 12 | 31 | 6s |  |
| System/Mod64Active/Kernel.cp | проверен | 218 / 27 / 38 | 163 | 122s |  |
| System/Mod64Active/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Kernel.cp | проверен | 219 / 26 / 43 | 161 | 115s |  |
| System/ModActive/Os.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Poller.cp | проверен | 2 / 0 / 0 | 2 | 0s |  |
| System/ModActive/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Tasks.cp | проверен | 11 / 19 / 81 | 123 | 161s | GUI |
| System_dev/Mod/ActionTrap.cp | проверен | 3 / 3 / 6 | 0 | 0s |  |
| System_dev/Mod/Basic.cp | проверен | 29 / 1 / 0 | 0 | 3s |  |
| System_dev/Mod/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod/Clock.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/Co.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/CoTests.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/GcBench.cp | проверен | 59 / 4 / 47 | 0 | 76s |  |
| System_dev/Mod/GcMany.cp | проверен | 24 / 4 / 9 | 9 | 4s |  |
| System_dev/Mod/GcStack.cp | проверен | 4 / 0 / 3 | 1 | 0s |  |
| System_dev/Mod/GcStacks.cp | проверен | 33 / 1 / 14 | 0 | 4s |  |
| System_dev/Mod/Heap.cp | проверен | 14 / 1 / 2 | 1 | 1s |  |
| System_dev/Mod/Hooks.cp | проверен | 13 / 1 / 4 | 5 | 9s |  |
| System_dev/Mod/InHeap.cp | проверен | 71 / 11 / 13 | 0 | 7s |  |
| System_dev/Mod/Int64.cp | проверен | 0 / 2 / 0 | 5 | 0s |  |
| System_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Perf.cp | проверен | 6 / 1 / 6 | 0 | 1s |  |
| System_dev/Mod/PinCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinFree.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Pins.cp | проверен | 91 / 0 / 14 | 0 | 66s |  |
| System_dev/Mod/Pump.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| System_dev/Mod/Regs.cp | проверен | 12 / 1 / 0 | 0 | 1s |  |
| System_dev/Mod/Support.cp | проверен | 11 / 4 / 0 | 0 | 0s |  |
| System_dev/Mod/Tasks.cp | проверен | 237 / 31 / 157 | 3 | 121s |  |
| System_dev/Mod/ThreadBench.cp | проверен | 14 / 1 / 9 | 9 | 12s |  |
| System_dev/Mod/ThreadHeap.cp | проверен | 109 / 19 / 26 | 9 | 73s |  |
| System_dev/Mod/Tomb.cp | проверен | 2 / 0 / 3 | 5 | 1s |  |
| System_dev/Mod/TombCode.cp | проверен | 1 / 0 / 0 | 0 | 1s |  |
| System_dev/Mod/TombHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Trap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/TrapStack.cp | проверен | 0 / 2 / 1 | 3 | 0s |  |
| System_dev/Mod/TryTrap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/UnloadGuard.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/UnloadGuardCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/WorkerThread.cp | проверен | 9 / 7 / 10 | 6 | 4s |  |
| System_dev/Mod64/Bench.cp | проверен | 192 / 19 / 71 | 0 | 33s |  |
| System_dev/Mod64/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod64/Clock.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod64/Co.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| System_dev/Mod64/SchedTrap.cp | проверен | 24 / 6 / 3 | 1 | 3s |  |
| System_dev/Mod64/StackDirs.cp | проверен | 95 / 5 / 31 | 3 | 69s |  |
| System_dev/Mod64/TasksObj.cp | проверен | 648 / 34 / 1038 | 89 | 154s |  |
| System_dev/Mod64/TasksSim.cp | проверен | 167 / 20 / 50 | 61 | 132s | GUI |
| System_dev/Mod64/Unload.cp | проверен | 8 / 2 / 6 | 4 | 94s | GUI |
| System_dev/Mod64/UnloadCode.cp | проверен | 11 / 2 / 0 | 0 | 0s |  |
| System_dev/Mod64Active/ThreadRegBench.cp | проверен | 11 / 0 / 2 | 0 | 3s |  |
| System_dev/Mod64Active/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod64Active/WinTasks.cp | проверен | 94 / 9 / 19 | 0 | 8s |  |
| System_dev/Mod64Active/WinThreadHeap.cp | проверен | 86 / 16 / 15 | 7 | 9s |  |
| System_dev/ModActive/Os.cp | проверен | 17 / 14 / 23 | 8 | 10s |  |
| System_dev/ModActive/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/ModWin/WinPace.cp | проверен | 0 / 0 / 12 | 5 | 162s |  |
| Text/Mod/Cmds.cp | проверен | 15 / 13 / 13 | 65 | 154s | GUI |
| Text/Mod/Controllers.cp | проверен | 57 / 33 / 230 | 105 | 153s | GUI |
| Text/Mod/Mappers.cp | проверен | 77 / 14 / 39 | 34 | 135s | GUI |
| Text/Mod/Models.cp | проверен | 224 / 51 / 40 | 78 | 144s | GUI |
| Text/Mod/Rulers.cp | проверен | 206 / 86 / 245 | 109 | 153s | GUI |
| Text/Mod/Setters.cp | проверен | 138 / 32 / 3 | 24 | 15s | GUI |
| Text/Mod/Views.cp | проверен | 61 / 14 / 178 | 112 | 153s | GUI |
| Unit/Mod/Assert.cp | проверен | 188 / 13 / 93 | 1 | 23s |  |
| Unit/Mod/Runner.cp | проверен | 68 / 33 / 27 | 13 | 144s | GUI |
| Unit_dev/Mod/BadSetup.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Cyr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Example.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Main.cp | проверен | 5 / 1 / 0 | 2 | 0s | GUI |
| Unit_dev/Mod/Probe.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Web/Mod/Deflate.cp | проверен | 84 / 10 / 118 | 36 | 153s |  |
| Web/Mod/Hpack.cp | проверен | 140 / 10 / 917 | 6 | 537s |  |
| Web/Mod/Http.cp | проверен | 60 / 17 / 120 | 14 | 153s |  |
| Web/Mod/Json.cp | проверен | 56 / 25 / 191 | 2 | 158s |  |
| Web/Mod/Multipart.cp | проверен | 51 / 10 / 29 | 4 | 154s |  |
| Web/Mod/Ws.cp | проверен | 93 / 52 / 14 | 0 | 135s |  |
| Web/Mod/WsDeflate.cp | проверен | 54 / 23 / 60 | 8 | 156s |  |
| Web/ModActive/Chain.cp | проверен | 148 / 28 / 12 | 25 | 120s |  |
| Web/ModActive/Client.cp | проверен | 74 / 14 / 178 | 10 | 156s |  |
| Web/ModActive/Elm.cp | проверен | 42 / 10 / 343 | 42 | 166s |  |
| Web/ModActive/Form.cp | проверен | 274 / 94 / 37 | 179 | 113s |  |
| Web/ModActive/H2.cp | проверен | 229 / 34 / 196 | 60 | 154s |  |
| Web/ModActive/H2Client.cp | проверен | 31 / 11 / 12 | 39 | 154s |  |
| Web/ModActive/H3.cp | проверен | 100 / 27 / 10 | 58 | 157s |  |
| Web/ModActive/H3Transport.cp | проверен | 256 / 66 / 132 | 29 | 153s |  |
| Web/ModActive/Qpack.cp | проверен | 339 / 81 / 223 | 25 | 153s |  |
| Web/ModActive/Quic.cp | проверен | 73 / 5 / 6 | 111 | 95s |  |
| Web/ModActive/QuicCrypto.cp | проверен | 290 / 26 / 91 | 5 | 170s |  |
| Web/ModActive/QuicServer.cp | проверен | 36 / 6 / 3 | 6 | 6s |  |
| Web/ModActive/QuicWire.cp | проверен | 102 / 54 / 9 | 4 | 21s |  |
| Web/ModActive/Reload.cp | проверен | 14 / 0 / 9 | 3 | 74s |  |
| Web/ModActive/Reply.cp | проверен | 431 / 101 / 156 | 35 | 153s |  |
| Web/ModActive/Server.cp | проверен | 311 / 32 / 75 | 111 | 153s |  |
| Web/ModActive/Sse.cp | проверен | 91 / 25 / 191 | 0 | 163s |  |
| Web/ModActive/Static.cp | проверен | 91 / 13 / 31 | 2 | 173s |  |
| Web/ModActive/Tls.cp | проверен | 14 / 8 / 6 | 10 | 103s |  |
| Web/ModActive/Transport.cp | проверен | 137 / 33 / 21 | 3 | 40s |  |
| Web/ModActive/TransportH2.cp | проверен | 65 / 15 / 30 | 32 | 153s |  |
| Web/ModActive/Upload.cp | проверен | 54 / 10 / 26 | 0 | 9s |  |
| Web/ModActive/WsActor.cp | проверен | 121 / 37 / 28 | 0 | 49s |  |
| Web/ModActive/WsClient.cp | проверен | 31 / 7 / 70 | 12 | 155s |  |
| Web/ModActive/WsServer.cp | проверен | 190 / 21 / 42 | 9 | 106s |  |
| Web_dev/Mod/Bench.cp | проверен | 2 / 3 / 1 | 3 | 1s |  |
| Web_dev/Mod/BenchChain.cp | проверен | 13 / 7 / 2 | 1 | 2s |  |
| Web_dev/Mod/Chain.cp | проверен | 44 / 11 / 498 | 25 | 157s |  |
| Web_dev/Mod/Client.cp | проверен | 33 / 5 / 97 | 2 | 142s |  |
| Web_dev/Mod/Compress.cp | проверен | 56 / 6 / 180 | 17 | 154s |  |
| Web_dev/Mod/CompressServe.cp | проверен | 57 / 3 / 30 | 4 | 91s |  |
| Web_dev/Mod/Deflate.cp | проверен | 141 / 7 / 306 | 8 | 155s |  |
| Web_dev/Mod/DeflateData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/Early.cp | проверен | 12 / 5 / 12 | 6 | 60s |  |
| Web_dev/Mod/Elm.cp | проверен | 117 / 5 / 27 | 50 | 157s |  |
| Web_dev/Mod/Form.cp | проверен | 94 / 5 / 50 | 15 | 103s |  |
| Web_dev/Mod/H2.cp | проверен | 35 / 19 / 15 | 26 | 155s |  |
| Web_dev/Mod/H2Cli.cp | проверен | 68 / 13 / 157 | 4 | 153s |  |
| Web_dev/Mod/H2Client.cp | проверен | 87 / 18 / 240 | 16 | 154s |  |
| Web_dev/Mod/H2Compress.cp | проверен | 31 / 8 / 69 | 2 | 153s |  |
| Web_dev/Mod/H2Serve.cp | проверен | 14 / 14 / 7 | 8 | 50s |  |
| Web_dev/Mod/H2Tail.cp | проверен | 117 / 24 / 102 | 55 | 157s |  |
| Web_dev/Mod/H2Tls.cp | проверен | 20 / 5 / 214 | 4 | 154s |  |
| Web_dev/Mod/H2Up.cp | проверен | 83 / 39 / 31 | 29 | 153s |  |
| Web_dev/Mod/H3.cp | проверен | 49 / 5 / 152 | 24 | 153s |  |
| Web_dev/Mod/H3Serve.cp | проверен | 97 / 16 / 138 | 0 | 157s |  |
| Web_dev/Mod/H3Transport.cp | проверен | 52 / 6 / 197 | 40 | 158s |  |
| Web_dev/Mod/Hpack.cp | проверен | 78 / 2 / 5 | 10 | 137s |  |
| Web_dev/Mod/Http.cp | проверен | 40 / 4 / 44 | 14 | 154s |  |
| Web_dev/Mod/Json.cp | проверен | 164 / 47 / 62 | 2 | 63s |  |
| Web_dev/Mod/JsonPkg.cp | проверен | 54 / 1 / 18 | 3 | 2s |  |
| Web_dev/Mod/Multipart.cp | проверен | 89 / 22 / 38 | 16 | 155s |  |
| Web_dev/Mod/Qpack.cp | проверен | 171 / 4 / 89 | 1 | 160s |  |
| Web_dev/Mod/Quic.cp | проверен | 51 / 5 / 212 | 57 | 156s |  |
| Web_dev/Mod/QuicCrypto.cp | проверен | 163 / 11 / 11 | 6 | 91s |  |
| Web_dev/Mod/QuicData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/QuicServer.cp | проверен | 56 / 6 / 113 | 6 | 156s |  |
| Web_dev/Mod/QuicWire.cp | проверен | 5 / 2 / 10 | 1 | 2s |  |
| Web_dev/Mod/Reload.cp | проверен | 13 / 2 / 33 | 36 | 158s |  |
| Web_dev/Mod/ReloadApp.cp | проверен | 11 / 3 / 2 | 0 | 1s |  |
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
| Web_dev/Mod/Reply.cp | проверен | 43 / 6 / 29 | 9 | 154s |  |
| Web_dev/Mod/Server.cp | проверен | 30 / 20 / 20 | 33 | 154s |  |
| Web_dev/Mod/Sse.cp | проверен | 17 / 8 / 18 | 7 | 157s |  |
| Web_dev/Mod/Transport.cp | проверен | 38 / 0 / 12 | 5 | 98s |  |
| Web_dev/Mod/TransportH2.cp | проверен | 24 / 14 / 24 | 44 | 164s |  |
| Web_dev/Mod/Upload.cp | проверен | 51 / 30 / 49 | 29 | 153s |  |
| Web_dev/Mod/Ws.cp | проверен | 14 / 0 / 4 | 0 | 1s |  |
| Web_dev/Mod/WsActor.cp | проверен | 138 / 9 / 33 | 22 | 155s |  |
| Web_dev/Mod/WsClient.cp | проверен | 14 / 4 / 159 | 4 | 153s |  |
| Web_dev/Mod/WsDeflate.cp | проверен | 120 / 27 / 119 | 41 | 153s |  |
| Web_dev/Mod/WsDeflateCli.cp | проверен | 2 / 0 / 39 | 2 | 97s |  |
| Web_dev/Mod/WsEcho.cp | проверен | 0 / 4 / 0 | 3 | 0s |  |
| Web_dev/Mod/WsServer.cp | проверен | 12 / 14 / 47 | 13 | 153s |  |
| Web_dev/Mod/WsTls.cp | проверен | 25 / 6 / 159 | 3 | 154s |  |
| Web_dev/Mod/WtServe.cp | проверен | 113 / 23 / 125 | 0 | 157s |  |
| Web_dev/Mod64/Scale.cp | проверен | 32 / 5 / 23 | 4 | 119s |  |
| Win/Mod/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Backends.cp | проверен | 6 / 0 / 0 | 31 | 111s | GUI |
| Win/Mod/Bitmaps.cp | проверен | 18 / 0 / 4 | 29 | 110s | GUI |
| Win/Mod/CFrames.cp | проверен | 6 / 6 / 13 | 216 | 154s | GUI |
| Win/Mod/Clipboard.cp | проверен | 0 / 4 / 0 | 3 | 80s | GUI |
| Win/Mod/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 16s | GUI |
| Win/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 5s |  |
| Win/Mod/Console.cp | проверен | 0 / 0 / 0 | 5 | 19s |  |
| Win/Mod/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Dates.cp | проверен | 0 / 0 / 2 | 2 | 33s |  |
| Win/Mod/Dialog.cp | проверен | 6 / 3 / 0 | 35 | 120s | GUI |
| Win/Mod/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Env.cp | проверен | 11 / 5 / 2 | 2 | 23s |  |
| Win/Mod/Files.cp | проверен | 26 / 5 / 7 | 63 | 103s |  |
| Win/Mod/Files64.cp | проверен | 26 / 5 / 7 | 58 | 103s |  |
| Win/Mod/Fonts.cp | проверен | 17 / 0 / 19 | 29 | 119s | GUI |
| Win/Mod/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gui.cp | проверен | 0 / 0 / 0 | 2 | 27s |  |
| Win/Mod/Init.cp | проверен | 0 / 0 / 0 | 6 | 96s | GUI |
| Win/Mod/IntDialog.cp | проверен | 0 / 0 / 0 | 9 | 400s |  |
| Win/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Win/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/Kernel.cp | проверен | 1 / 1 / 1 | 28 | 166s |  |
| Win/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Mechanisms.cp | проверен | 1 / 2 / 1 | 28 | 104s | GUI |
| Win/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/PackedFiles.cp | проверен | 30 / 4 / 2 | 48 | 102s |  |
| Win/Mod/Pictures.cp | проверен | 5 / 5 / 1 | 29 | 110s | GUI |
| Win/Mod/Ports.cp | проверен | 9 / 0 / 2 | 39 | 99s | GUI |
| Win/Mod/Printers.cp | проверен | 0 / 0 / 0 | 20 | 93s | GUI |
| Win/Mod/Rasters.cp | проверен | 28 / 5 / 5 | 4 | 63s | GUI |
| Win/Mod/Registry.cp | проверен | 0 / 0 / 0 | 12 | 325s |  |
| Win/Mod/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 28s | GUI |
| Win/Mod/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/SqlOdbc.cp | проверен | 5 / 0 / 0 | 23 | 80s |  |
| Win/Mod/SqlOdbc3.cp | проверен | 5 / 0 / 0 | 23 | 60s |  |
| Win/Mod/TabFrames.cp | проверен | 14 / 7 / 16 | 22 | 510s | GUI |
| Win/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 13 | 154s | GUI |
| Win/Mod/Windows.cp | проверен | 5 / 4 / 1 | 90 | 139s | GUI |
| Win/Mod64/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Backends.cp | проверен | 10 / 2 / 17 | 30 | 154s | GUI |
| Win/Mod64/Bitmaps.cp | проверен | 23 / 3 / 4 | 28 | 113s | GUI |
| Win/Mod64/CFrames.cp | проверен | 6 / 6 / 14 | 216 | 155s | GUI |
| Win/Mod64/Clipboard.cp | проверен | 0 / 0 / 0 | 27 | 93s | GUI |
| Win/Mod64/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 15s | GUI |
| Win/Mod64/Config.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Win/Mod64/Console.cp | проверен | 0 / 0 / 0 | 5 | 16s |  |
| Win/Mod64/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Dates.cp | проверен | 0 / 0 / 2 | 2 | 32s |  |
| Win/Mod64/Dialog.cp | проверен | 2 / 0 / 0 | 21 | 102s | GUI |
| Win/Mod64/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Env.cp | проверен | 14 / 5 / 2 | 1 | 35s |  |
| Win/Mod64/Files.cp | проверен | 31 / 8 / 10 | 42 | 125s |  |
| Win/Mod64/Files64.cp | проверен | 18 / 6 / 6 | 45 | 118s |  |
| Win/Mod64/Fonts.cp | проверен | 13 / 0 / 15 | 30 | 118s | GUI |
| Win/Mod64/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gui.cp | проверен | 0 / 0 / 0 | 1 | 13s |  |
| Win/Mod64/Init.cp | проверен | 0 / 0 / 1 | 5 | 112s | GUI |
| Win/Mod64/Kernel.cp | проверен | 0 / 0 / 2 | 48 | 93s |  |
| Win/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 5s |  |
| Win/Mod64/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Mechanisms.cp | проверен | 1 / 2 / 1 | 56 | 109s | GUI |
| Win/Mod64/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ntdll.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Pace.cp | проверен | 1 / 1 / 0 | 3 | 30s |  |
| Win/Mod64/PackedFiles.cp | проверен | 30 / 4 / 2 | 48 | 100s |  |
| Win/Mod64/Pictures.cp | проверен | 16 / 6 / 13 | 26 | 161s | GUI |
| Win/Mod64/Ports.cp | проверен | 13 / 0 / 2 | 36 | 102s | GUI |
| Win/Mod64/Printers.cp | проверен | 0 / 0 / 0 | 20 | 98s | GUI |
| Win/Mod64/Rasters.cp | проверен | 28 / 5 / 5 | 4 | 51s | GUI |
| Win/Mod64/Registry.cp | проверен | 0 / 0 / 0 | 12 | 100s |  |
| Win/Mod64/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 12s | GUI |
| Win/Mod64/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/SqlOdbc.cp | проверен | 5 / 0 / 0 | 23 | 89s |  |
| Win/Mod64/SqlOdbc3.cp | проверен | 5 / 0 / 0 | 23 | 70s |  |
| Win/Mod64/TabFrames.cp | проверен | 14 / 7 / 16 | 23 | 501s | GUI |
| Win/Mod64/TextConv.cp | проверен | 9 / 3 / 0 | 13 | 99s | GUI |
| Win/Mod64/Trace.cp | проверен | 41 / 1 / 7 | 1 | 52s |  |
| Win/Mod64/Windows.cp | проверен | 5 / 4 / 1 | 90 | 131s | GUI |
| Win/Mod64Active/AsyncWork.cp | проверен | 22 / 4 / 7 | 10 | 106s |  |
| Win/Mod64Active/BCrypt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Console.cp | проверен | 19 / 10 / 0 | 10 | 122s |  |
| Win/Mod64Active/Kernel.cp | проверен | 0 / 0 / 2 | 58 | 98s |  |
| Win/Mod64Active/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Os.cp | проверен | 0 / 1 / 41 | 41 | 154s |  |
| Win/Mod64Active/Sock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Xhtml/Mod/EntitySets.cp | проверен | 1 / 6 / 0 | 0 | 0s |  |
| Xhtml/Mod/Exporter.cp | проверен | 43 / 31 / 11 | 13 | 46s | GUI |
| Xhtml/Mod/StdFileWriters.cp | проверен | 51 / 13 / 59 | 8 | 154s |  |
| Xhtml/Mod/TextTableMarkers.cp | проверен | 58 / 1 / 11 | 0 | 2s | GUI |
| Xhtml/Mod/Writers.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
