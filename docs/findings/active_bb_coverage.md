# Покрытие active_bb модулями (диалект CP)

Сгенерировано `scripts/sweep/sweep.sh` (прогон от 2026-12-23); см. `active_bb.md`. Числа: proved / failed / unknown режима безопасности; SKIPPED — число пропущенных процедур.

| модуль | статус | безопасность: proved / failed / unknown или причина | SKIPPED | время | GUI |
|---|---|---|---|---|---|
| Actor/ModActive/Dense.cp | проверен | 79 / 21 / 40 | 22 | 13s |  |
| Actor/ModActive/FileJournal.cp | проверен | 90 / 38 / 29 | 8 | 150s |  |
| Actor/ModActive/Flow.cp | проверен | 155 / 38 / 65 | 0 | 17s |  |
| Actor/ModActive/Journal.cp | проверен | 103 / 11 / 55 | 1 | 58s |  |
| Actor/ModActive/KvJournal.cp | проверен | 119 / 13 / 30 | 9 | 65s |  |
| Actor/ModActive/Rx.cp | проверен | 145 / 15 / 2282 | 141 | 154s |  |
| Actor/ModActive/Seq.cp | проверен | 169 / 14 / 45 | 28 | 27s |  |
| Actor/ModActive/V.cp | проверен | 58 / 23 / 67 | 463 | 153s |  |
| Actor/ModActive/VDebug.cp | проверен | 45 / 18 / 100 | 14 | 153s |  |
| Actor/ModActive/VDebugView.cp | проверен | 3 / 7 / 3 | 25 | 46s | GUI |
| Actor/ModActive/VGrain.cp | проверен | 49 / 28 / 223 | 373 | 155s |  |
| Actor/ModActive/VHash.cp | проверен | 16 / 6 / 10 | 0 | 29s |  |
| Actor/ModActive/VJournal.cp | проверен | 49 / 31 / 15 | 22 | 64s |  |
| Actor/ModActive/VNet.cp | проверен | 118 / 20 / 113 | 34 | 153s |  |
| Actor/ModActive/VNetTcp.cp | проверен | 94 / 15 / 30 | 9 | 41s |  |
| Actor/ModActive/VOs.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VOs__Lin.cp | проверен | 1 / 2 / 2 | 2 | 0s |  |
| Actor/ModActive/VOs__Win.cp | проверен | 10 / 1 / 3 | 5 | 1s |  |
| Actor/ModActive/VPersist.cp | проверен | 112 / 19 / 52 | 57 | 22s |  |
| Actor/ModActive/VRemind.cp | проверен | 7 / 13 / 13 | 49 | 8s |  |
| Actor/ModActive/VSec.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VSim.cp | проверен | 112 / 33 / 33 | 33 | 153s |  |
| Actor/ModActive/VSimNet.cp | проверен | 17 / 0 / 3 | 0 | 1s |  |
| Actor/ModActive/VStream.cp | проверен | 66 / 11 / 11 | 31 | 28s |  |
| Actor/ModActive/VTask.cp | проверен | 122 / 26 / 11 | 106 | 63s |  |
| Actor/ModActive/VTls.cp | проверен | 31 / 7 / 8 | 75 | 95s |  |
| Actor/ModActive/VWindow.cp | проверен | 33 / 32 / 27 | 1 | 72s |  |
| Actor_dev/Mod/Atomic.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/Dense.cp | проверен | 264 / 63 / 101 | 2 | 103s |  |
| Actor_dev/Mod/DenseStress.cp | проверен | 26 / 10 / 44 | 4 | 136s |  |
| Actor_dev/Mod/DenseUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/DenseUnloadCode.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Actor_dev/Mod/Flow.cp | проверен | 532 / 321 / 447 | 10 | 153s |  |
| Actor_dev/Mod/GdbProbe.cp | проверен | 29 / 11 / 33 | 0 | 9s |  |
| Actor_dev/Mod/GrainUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/GrainUnloadCode.cp | проверен | 0 / 14 / 1 | 0 | 1s |  |
| Actor_dev/Mod/LayoutProbe.cp | проверен | 2 / 3 / 103 | 100 | 138s |  |
| Actor_dev/Mod/Rx.cp | проверен | 320 / 125 / 1452 | 63 | 153s |  |
| Actor_dev/Mod/Seq.cp | проверен | 308 / 107 / 46 | 3 | 156s |  |
| Actor_dev/Mod/Swap.cp | проверен | 151 / 0 / 153 | 0 | 66s |  |
| Actor_dev/Mod/SwapArr1.cp | проверен | 278 / 5 / 1 | 0 | 4s |  |
| Actor_dev/Mod/SwapArr2.cp | проверен | 268 / 14 / 1 | 0 | 4s |  |
| Actor_dev/Mod/SwapArr3.cp | проверен | 62 / 3 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapGrid1.cp | проверен | 0 / 0 / 0 | 13 | 4s |  |
| Actor_dev/Mod/SwapGrid2.cp | проверен | 0 / 0 / 0 | 13 | 1s |  |
| Actor_dev/Mod/SwapHold.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapK1.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK2.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapMsg.cp | проверен | 0 / 2 / 2 | 0 | 0s |  |
| Actor_dev/Mod/SwapRx1.cp | проверен | 576 / 323 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapRx2.cp | проверен | 576 / 323 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapRx3.cp | проверен | 576 / 323 / 0 | 0 | 10s |  |
| Actor_dev/Mod/SwapSame.cp | проверен | 24 / 1 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSameB.cp | проверен | 36 / 2 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSameUse.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSeq1.cp | проверен | 110 / 24 / 0 | 0 | 36s |  |
| Actor_dev/Mod/SwapSeq2.cp | проверен | 110 / 24 / 0 | 0 | 36s |  |
| Actor_dev/Mod/SwapV1.cp | проверен | 72 / 4 / 13 | 0 | 1s |  |
| Actor_dev/Mod/SwapV2.cp | проверен | 60 / 5 / 13 | 0 | 1s |  |
| Actor_dev/Mod/ThreadsLibc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/ThreadsProbe.cp | проверен | 67 / 17 / 7 | 14 | 41s |  |
| Actor_dev/Mod/V.cp | проверен | 160 / 11 / 53 | 19 | 153s |  |
| Actor_dev/Mod/VAnts.cp | проверен | 504 / 39 / 677 | 0 | 163s |  |
| Actor_dev/Mod/VAntsNet.cp | проверен | 55 / 29 / 7 | 66 | 119s |  |
| Actor_dev/Mod/VAntsStress.cp | проверен | 4 / 9 / 44 | 4 | 153s |  |
| Actor_dev/Mod/VAntsTest.cp | проверен | 18 / 5 / 23 | 2 | 15s |  |
| Actor_dev/Mod/VDebug.cp | проверен | 109 / 11 / 15 | 17 | 129s | GUI |
| Actor_dev/Mod/VDebugGui.cp | проверен | 14 / 4 / 4 | 1 | 4s | GUI |
| Actor_dev/Mod/VGrain.cp | проверен | 1170 / 34 / 116 | 23 | 154s |  |
| Actor_dev/Mod/VGrainLog.cp | проверен | 83 / 16 / 24 | 8 | 128s |  |
| Actor_dev/Mod/VGrainPar.cp | проверен | 1197 / 36 / 1120 | 19 | 153s |  |
| Actor_dev/Mod/VGrainStress.cp | проверен | 179 / 17 / 59 | 5 | 154s |  |
| Actor_dev/Mod/VJournal.cp | проверен | 440 / 37 / 34 | 13 | 93s |  |
| Actor_dev/Mod/VNet.cp | проверен | 150 / 12 / 22 | 9 | 49s |  |
| Actor_dev/Mod/VNetTcp.cp | проверен | 60 / 4 / 37 | 0 | 41s |  |
| Actor_dev/Mod/VNode.cp | проверен | 110 / 14 / 1 | 9 | 52s |  |
| Actor_dev/Mod/VOs.cp | проверен | 27 / 14 / 28 | 0 | 5s |  |
| Actor_dev/Mod/VPar.cp | проверен | 432 / 7 / 6 | 191 | 99s |  |
| Actor_dev/Mod/VPersist.cp | проверен | 191 / 37 / 1382 | 353 | 154s |  |
| Actor_dev/Mod/VProf.cp | проверен | 58 / 3 / 11 | 7 | 21s |  |
| Actor_dev/Mod/VProfBench.cp | проверен | 29 / 0 / 0 | 3 | 2s |  |
| Actor_dev/Mod/VProfBenchOn.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Actor_dev/Mod/VProfBenchSamp.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Actor_dev/Mod/VRemind.cp | проверен | 278 / 14 / 177 | 3 | 153s |  |
| Actor_dev/Mod/VRemindStress.cp | проверен | 4 / 3 / 3 | 20 | 12s |  |
| Actor_dev/Mod/VSim.cp | проверен | 473 / 12 / 82 | 1 | 131s |  |
| Actor_dev/Mod/VSimNet.cp | проверен | 62 / 9 / 22 | 6 | 97s |  |
| Actor_dev/Mod/VStream.cp | проверен | 198 / 17 / 27 | 16 | 143s |  |
| Actor_dev/Mod/VStress.cp | проверен | 475 / 36 / 69 | 9 | 153s |  |
| Actor_dev/Mod/VStressUtil.cp | проверен | 10 / 7 / 10 | 0 | 3s |  |
| Actor_dev/Mod/VSup.cp | проверен | 237 / 13 / 79 | 0 | 89s |  |
| Actor_dev/Mod/VTask.cp | проверен | 118 / 1 / 77 | 0 | 90s |  |
| Actor_dev/Mod/VTls.cp | проверен | 38 / 4 / 20 | 81 | 128s |  |
| Actor_dev/Mod/VTlsData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/VWindow.cp | проверен | 388 / 25 / 35 | 10 | 154s |  |
| Actor_dev/Mod/VWorkers.cp | проверен | 6 / 4 / 1 | 17 | 4s |  |
| Actor_dev/Mod/ZeroProbe.cp | проверен | 106 / 4 / 17 | 7 | 58s |  |
| Actor_dev/Mod64/VGui.cp | проверен | 35 / 1 / 9 | 2 | 2s |  |
| Aitools/Mod/ExportBlackBox.cp | проверен | 12 / 2 / 5 | 5 | 5s | GUI |
| Aitools/Mod/ImportCp.cp | проверен | 20 / 1 / 2 | 1 | 22s | GUI |
| Async/Mod64/WinSock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Async/Mod64Active/Computon.cp | проверен | 69 / 17 / 11 | 31 | 25s |  |
| Async/Mod64Active/Mpi.cp | проверен | 16 / 9 / 1 | 10 | 83s |  |
| Async/Mod64Active/Work.cp | проверен | 5 / 0 / 1 | 5 | 1s |  |
| Async/Mod64Active/WorkLin.cp | проверен | 18 / 0 / 2 | 10 | 1s |  |
| Async/ModActive/Chan.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Async/ModActive/Event.cp | проверен | 171 / 157 / 25 | 4 | 148s |  |
| Async/ModActive/IO.cp | проверен | 13 / 2 / 10 | 0 | 12s |  |
| Async/ModActive/Once.cp | проверен | 102 / 3 / 0 | 0 | 1s |  |
| Async/ModActive/Proto.cp | проверен | 198 / 38 / 52 | 2 | 100s |  |
| Async/ModActive/Select.cp | проверен | 114 / 18 / 18 | 14 | 37s |  |
| Async/ModActive/Stm.cp | проверен | 11 / 7 / 266 | 15 | 155s |  |
| Async_dev/Mod/Channels.cp | проверен | 218 / 20 / 103 | 0 | 51s |  |
| Async_dev/Mod/CtxChan.cp | проверен | 320 / 10 / 102 | 0 | 68s |  |
| Async_dev/Mod/CtxSleep.cp | проверен | 72 / 5 / 19 | 0 | 4s |  |
| Async_dev/Mod/Events.cp | проверен | 192 / 6 / 274 | 26 | 154s |  |
| Async_dev/Mod/IO.cp | проверен | 96 / 3 / 135 | 0 | 153s |  |
| Async_dev/Mod/Poller.cp | проверен | 83 / 9 / 155 | 1 | 153s |  |
| Async_dev/Mod/Protocol.cp | проверен | 70 / 10 / 55 | 0 | 30s |  |
| Async_dev/Mod/Stm.cp | проверен | 80 / 10 / 26 | 27 | 11s |  |
| Async_dev/Mod64/Bench.cp | проверен | 174 / 12 / 136 | 5 | 87s |  |
| Async_dev/Mod64/Computons.cp | проверен | 114 / 4 / 53 | 3 | 68s |  |
| Async_dev/Mod64/Mpi.cp | проверен | 27 / 1 / 13 | 0 | 7s |  |
| Async_dev/Mod64/Stacks.cp | проверен | 100 / 6 / 59 | 1 | 61s |  |
| Async_dev/Mod64/Workers.cp | проверен | 7 / 0 / 17 | 3 | 56s |  |
| Async_dev/Mod64Active/WinWorkers.cp | проверен | 1 / 0 / 5 | 7 | 144s |  |
| Cas/Mod/Change.cp | проверен | 67 / 14 / 72 | 10 | 129s |  |
| Cas/Mod/Chunk.cp | проверен | 30 / 3 / 2 | 0 | 5s |  |
| Cas/Mod/Files.cp | проверен | 22 / 3 / 14 | 4 | 2s |  |
| Cas/Mod/Hash.cp | проверен | 120 / 8 / 190 | 0 | 115s |  |
| Cas/Mod/Store.cp | проверен | 68 / 2 / 20 | 0 | 3s |  |
| Cas/Mod/Tree.cp | проверен | 37 / 11 / 40 | 1 | 49s |  |
| Cas_dev/Mod/Bench.cp | проверен | 7 / 0 / 2 | 4 | 3s |  |
| Cas_dev/Mod/Change.cp | проверен | 28 / 6 / 46 | 0 | 3s |  |
| Cas_dev/Mod/Chunk.cp | проверен | 8 / 1 / 1 | 8 | 16s |  |
| Cas_dev/Mod/Hash.cp | проверен | 50 / 7 / 20 | 1 | 2s |  |
| Cas_dev/Mod/Store.cp | проверен | 130 / 8 / 71 | 1 | 40s |  |
| Cas_dev/Mod/Tree.cp | проверен | 26 / 5 / 19 | 9 | 27s |  |
| Check/Mod/CCallAlias.cp | проверен | 2 / 0 / 22 | 0 | 1s |  |
| Check/Mod/Callback64.cp | проверен | 0 / 2 / 1 | 2 | 0s |  |
| Check/Mod/Callback64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Callback64Native.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Callback64Probe.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Charts.cp | проверен | 719 / 9 / 23 | 14 | 145s | GUI |
| Check/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Check/Mod/CodeDataGap.cp | проверен | 12 / 0 / 4 | 0 | 0s |  |
| Check/Mod/Combo.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Compiler64.cp | проверен | 0 / 1 / 1 | 0 | 1s |  |
| Check/Mod/DialogGet.cp | проверен | 0 / 1 / 0 | 5 | 1s |  |
| Check/Mod/Elf64.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Elf64State.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Files64.cp | проверен | 7 / 1 / 2 | 0 | 0s |  |
| Check/Mod/HeapSpy.cp | проверен | 16 / 0 / 0 | 1 | 3s | GUI |
| Check/Mod/HeapSpyAuto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/HrKernel32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/HrTest.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/HrUser32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/InsistentActions.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Kernel2.cp | проверен | 38 / 1 / 67 | 0 | 153s |  |
| Check/Mod/Librarian.cp | проверен | 4 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod/LinDrag64.cp | проверен | 0 / 0 / 0 | 4 | 2s | GUI |
| Check/Mod/LinDragAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk3.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LinGtk3Auto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4.cp | проверен | 17 / 0 / 4 | 9 | 89s | GUI |
| Check/Mod/LinGtk4Auto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinGtk4Manual.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinGui64.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Check/Mod/LinGuiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinHeap64.cp | проверен | 4 / 1 / 0 | 6 | 0s |  |
| Check/Mod/LinMath64.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinPrinting.cp | проверен | 0 / 0 / 2 | 3 | 20s | GUI |
| Check/Mod/LinPrintingAuto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinScroll.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Check/Mod/LinScrollAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinSignalApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinSignals.cp | проверен | 10 / 4 / 8 | 1 | 2s |  |
| Check/Mod/LinTextDrag.cp | проверен | 0 / 0 / 2 | 1 | 1s | GUI |
| Check/Mod/LinTextDragAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LoaderBroken.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Check/Mod/LoaderDep.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Check/Mod/LoaderLegacy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LoaderPlugin.cp | заблокирован | процедура импорта `N.RtlLookupFunctionEntry` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/LoaderState.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Log.cp | проверен | 44 / 13 / 105 | 0 | 78s |  |
| Check/Mod/Loop.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Check/Mod/Math64.cp | проверен | 0 / 2 / 0 | 19 | 0s |  |
| Check/Mod/MaxMemory.cp | проверен | 13 / 0 / 1 | 0 | 0s |  |
| Check/Mod/MdiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/MdiColorAuto32.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/MdiFramework64.cp | проверен | 0 / 0 / 0 | 1 | 64s | GUI |
| Check/Mod/Multiline.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Pe64Dep.cp | проверен | 0 / 2 / 0 | 0 | 5s |  |
| Check/Mod/Pe64Main.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64MainGui.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64User32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResourceApi64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResources32.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/PeResources64.cp | проверен | 1 / 0 / 5 | 0 | 0s |  |
| Check/Mod/Position.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Check/Mod/RastersPng.cp | проверен | 3 / 1 / 1 | 2 | 0s | GUI |
| Check/Mod/RealFormat64.cp | проверен | 0 / 1 / 2 | 1 | 1s |  |
| Check/Mod/SandBox.cp | проверен | 2 / 1 / 1 | 2 | 0s |  |
| Check/Mod/Selectors.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/SymLinks.cp | проверен | 12 / 2 / 4 | 0 | 1s |  |
| Check/Mod/TestHr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/TimedExecute.cp | проверен | 0 / 0 / 3 | 0 | 0s |  |
| Check/Mod/Wheeler.cp | проверен | 350 / 2 / 4 | 0 | 10s | GUI |
| Check/Mod/WinApi64.cp | заблокирован | тип импорта `A.IMAGE_OPTIONAL_HEADER64` не выражен в заглушке |  |  |  |
| Check/Mod/WinBitmapLayout64.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Check/Mod/WinCFrames64.cp | проверен | 0 / 2 / 0 | 2 | 71s | GUI |
| Check/Mod/WinCFramesLayout64.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Check/Mod/WinClipboard64.cp | проверен | 0 / 0 / 1 | 3 | 53s | GUI |
| Check/Mod/WinClipboardConfig64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinColor32.cp | проверен | 0 / 0 / 0 | 5 | 31s | GUI |
| Check/Mod/WinColor64.cp | проверен | 0 / 1 / 0 | 3 | 71s | GUI |
| Check/Mod/WinCtlLayout64.cp | проверен | 0 / 0 / 0 | 0 | 2s |  |
| Check/Mod/WinDrag64.cp | проверен | 2 / 2 / 16 | 8 | 158s | GUI |
| Check/Mod/WinDragConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinDragProbe64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/WinExternal64.cp | проверен | 0 / 0 / 1 | 3 | 23s | GUI |
| Check/Mod/WinExternalConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinFiles64.cp | проверен | 1 / 4 / 4 | 8 | 133s |  |
| Check/Mod/WinFilesLong64.cp | проверен | 1 / 2 / 4 | 16 | 140s |  |
| Check/Mod/WinFramework64.cp | проверен | 0 / 0 / 0 | 3 | 94s | GUI |
| Check/Mod/WinFrameworkAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinGui64.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Check/Mod/WinGuiConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinHeap64.cp | проверен | 4 / 1 / 1 | 6 | 95s | GUI |
| Check/Mod/WinHeapConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinKernel64.cp | проверен | 0 / 2 / 1 | 1 | 57s |  |
| Check/Mod/WinKernel64Recovery.cp | проверен | 0 / 3 / 2 | 2 | 144s |  |
| Check/Mod/WinKernel64Recursive.cp | проверен | 0 / 2 / 0 | 0 | 6s |  |
| Check/Mod/WinLoader64.cp | заблокирован | процедура импорта `WinKernel.WkWrite` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinMMLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinMath64.cp | проверен | 0 / 0 / 0 | 1 | 8s |  |
| Check/Mod/WinNetLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinPrinting64.cp | проверен | 0 / 1 / 0 | 2 | 65s | GUI |
| Check/Mod/WinProfiler64.cp | проверен | 3 / 0 / 1 | 1 | 41s |  |
| Check/Mod/WinProfilerAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinRealFormat64.cp | проверен | 0 / 0 / 0 | 1 | 5s |  |
| Check/Mod/WinStartup64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinSubsystem64.cp | проверен | 0 / 0 / 0 | 2 | 87s |  |
| Check/Mod/WinV24Layout64.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Check/Mod/WindowsTitles.cp | проверен | 1 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod64/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Com/Mod/Aggregate.cp | проверен | 3 / 0 / 1 | 10 | 98s |  |
| Com/Mod/Connect.cp | проверен | 11 / 2 / 3 | 33 | 102s |  |
| Com/Mod/Debug.cp | проверен | 10 / 1 / 0 | 10 | 110s | GUI |
| Com/Mod/Enum.cp | проверен | 35 / 4 / 5 | 13 | 99s |  |
| Com/Mod/EnumRect.cp | проверен | 18 / 1 / 2 | 1 | 53s |  |
| Com/Mod/InterfaceGen.cp | проверен | 0 / 0 / 0 | 9 | 49s | GUI |
| Com/Mod/Koala.cp | проверен | 0 / 2 / 0 | 2 | 19s |  |
| Com/Mod/KoalaDll.cp | проверен | 0 / 3 / 0 | 2 | 19s |  |
| Com/Mod/KoalaExe.cp | проверен | 0 / 3 / 0 | 5 | 28s |  |
| Com/Mod/KoalaTst.cp | проверен | 6 / 1 / 0 | 1 | 32s |  |
| Com/Mod/Object.cp | проверен | 5 / 4 / 0 | 29 | 98s |  |
| Com/Mod/PhoneBook.cp | проверен | 11 / 4 / 2 | 3 | 57s |  |
| Com/Mod/PhoneBookActiveX.cp | проверен | 14 / 5 / 11 | 6 | 106s |  |
| Com/Mod/PhoneBookClient.cp | проверен | 0 / 0 / 0 | 1 | 38s |  |
| Com/Mod/Tools.cp | проверен | 0 / 0 / 0 | 20 | 76s |  |
| Com/Mod/TypeLibs.cp | проверен | 0 / 0 / 0 | 31 | 92s | GUI |
| Comm/Mod/ObxStreamsClient.cp | проверен | 34 / 2 / 7 | 1 | 4s | GUI |
| Comm/Mod/ObxStreamsServer.cp | проверен | 15 / 2 / 9 | 1 | 7s | GUI |
| Comm/Mod/Streams.cp | проверен | 0 / 2 / 2 | 0 | 24s |  |
| Comm/Mod/TCP.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Comm/Mod/TCP__Fbsd.cp | проверен | 85 / 15 / 26 | 7 | 18s |  |
| Comm/Mod/TCP__Lin.cp | проверен | 72 / 15 / 19 | 8 | 18s |  |
| Comm/Mod/TCP__Nbsd.cp | проверен | 85 / 15 / 26 | 7 | 19s |  |
| Comm/Mod/TCP__Obsd.cp | проверен | 85 / 15 / 26 | 7 | 18s |  |
| Comm/Mod/TCP__Win.cp | проверен | 34 / 9 / 13 | 21 | 131s |  |
| Comm/Mod/V24.cp | проверен | 0 / 10 / 0 | 5 | 1s |  |
| Comm/Mod/V24__Fbsd.cp | проверен | 54 / 19 / 17 | 1 | 2s |  |
| Comm/Mod/V24__Lin.cp | проверен | 54 / 19 / 17 | 1 | 2s |  |
| Comm/Mod/V24__Nbsd.cp | проверен | 54 / 19 / 17 | 1 | 2s |  |
| Comm/Mod/V24__Obsd.cp | проверен | 54 / 19 / 17 | 1 | 2s |  |
| Comm/Mod/V24__Win.cp | проверен | 86 / 34 / 18 | 1 | 252s |  |
| Comm_dev/Mod/Fixes.cp | проверен | 19 / 0 / 13 | 0 | 14s |  |
| Comm_dev/Mod/FixesLin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Comm_dev/Mod64/Resolver.cp | проверен | 3 / 0 / 9 | 1 | 2s |  |
| Cons/Mod/Compiler.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Cons/Mod/Fonts.cp | проверен | 4 / 2 / 2 | 0 | 7s | GUI |
| Cons/Mod/Interp.cp | проверен | 1 / 2 / 6 | 4 | 11s | GUI |
| Cons/Mod/Log.cp | проверен | 19 / 2 / 9 | 2 | 15s |  |
| Cons/Mod/Windows.cp | проверен | 14 / 35 / 2 | 1 | 12s | GUI |
| Crypto/Mod/AES.cp | проверен | 289 / 2 / 334 | 5 | 161s |  |
| Crypto/Mod/ARC4.cp | проверен | 53 / 16 / 2 | 1 | 6s |  |
| Crypto/Mod/ASN1.cp | проверен | 111 / 7 / 10 | 1 | 35s |  |
| Crypto/Mod/AesNi.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/AosBIT.cp | проверен | 43 / 30 / 1 | 9 | 16s |  |
| Crypto/Mod/AosBigNumbers.cp | проверен | 124 / 52 / 204 | 40 | 153s |  |
| Crypto/Mod/AosClock.cp | проверен | 26 / 1 / 12 | 0 | 2s |  |
| Crypto/Mod/AosCommStreams.cp | проверен | 9 / 5 / 0 | 6 | 1s |  |
| Crypto/Mod/AosCompat.cp | проверен | 52 / 49 / 2 | 44 | 14s |  |
| Crypto/Mod/AosDates.cp | проверен | 274 / 58 / 300 | 0 | 155s |  |
| Crypto/Mod/AosFileStreams.cp | проверен | 48 / 15 / 15 | 9 | 24s |  |
| Crypto/Mod/AosIP.cp | проверен | 86 / 0 / 30 | 3 | 38s |  |
| Crypto/Mod/AosPipes.cp | проверен | 34 / 23 / 81 | 3 | 153s |  |
| Crypto/Mod/AosRandom.cp | проверен | 149 / 15 / 41 | 4 | 137s |  |
| Crypto/Mod/AosRealConversions.cp | проверен | 0 / 7 / 0 | 7 | 0s |  |
| Crypto/Mod/AosStreams.cp | проверен | 92 / 11 / 2036 | 67 | 171s |  |
| Crypto/Mod/AosStrings.cp | проверен | 87 / 23 / 1257 | 17 | 156s |  |
| Crypto/Mod/AosTCP.cp | проверен | 24 / 2 / 0 | 2 | 1s |  |
| Crypto/Mod/Arch.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Crypto/Mod/Base64.cp | проверен | 138 / 26 / 44 | 0 | 11s |  |
| Crypto/Mod/Blowfish.cp | проверен | 358 / 6 / 0 | 8 | 51s |  |
| Crypto/Mod/CAST.cp | проверен | 219 / 22 / 1025 | 6 | 153s |  |
| Crypto/Mod/ChaCha20.cp | проверен | 62 / 4 / 60 | 6 | 103s |  |
| Crypto/Mod/Ciphers.cp | проверен | 72 / 11 / 17 | 2 | 11s |  |
| Crypto/Mod/Cnsa.cp | проверен | 54 / 7 / 28 | 1 | 140s |  |
| Crypto/Mod/DES.cp | проверен | 241 / 6 / 30 | 4 | 73s |  |
| Crypto/Mod/DES3.cp | проверен | 35 / 4 / 0 | 4 | 1s |  |
| Crypto/Mod/DiffieHellman.cp | проверен | 14 / 2 / 0 | 2 | 14s |  |
| Crypto/Mod/EC.cp | проверен | 159 / 30 / 59 | 19 | 115s |  |
| Crypto/Mod/ECDSA.cp | проверен | 85 / 9 / 5 | 0 | 19s |  |
| Crypto/Mod/Ed25519.cp | проверен | 131 / 6 / 13 | 1 | 107s |  |
| Crypto/Mod/FieldElement.cp | проверен | 123 / 4 / 0 | 7 | 4s |  |
| Crypto/Mod/Fortuna.cp | проверен | 97 / 36 / 42 | 7 | 84s |  |
| Crypto/Mod/FortunaRng.cp | проверен | 119 / 28 / 43 | 8 | 72s |  |
| Crypto/Mod/Gcm.cp | проверен | 117 / 18 / 13 | 18 | 145s |  |
| Crypto/Mod/HKDF.cp | проверен | 37 / 0 / 17 | 0 | 16s |  |
| Crypto/Mod/HMAC.cp | проверен | 64 / 8 / 18 | 0 | 8s |  |
| Crypto/Mod/Hashes.cp | проверен | 4 / 3 / 0 | 2 | 0s |  |
| Crypto/Mod/IDEA.cp | проверен | 32 / 10 / 128 | 6 | 155s |  |
| Crypto/Mod/KeccakF1600.cp | проверен | 167 / 4 / 7 | 7 | 52s |  |
| Crypto/Mod/KeccakSponge.cp | проверен | 102 / 20 / 35 | 0 | 37s |  |
| Crypto/Mod/LMS.cp | проверен | 286 / 27 / 367 | 13 | 153s |  |
| Crypto/Mod/MD5.cp | проверен | 41 / 3 / 65 | 3 | 47s |  |
| Crypto/Mod/MLDSA.cp | проверен | 216 / 52 / 10 | 32 | 153s |  |
| Crypto/Mod/MLKEM.cp | проверен | 85 / 43 / 153 | 18 | 170s |  |
| Crypto/Mod/ModExp.cp | проверен | 5 / 2 / 2 | 4 | 26s |  |
| Crypto/Mod/MontAsm.cp | проверен | 9 / 7 / 0 | 3 | 0s |  |
| Crypto/Mod/OcspFetch.cp | проверен | 94 / 7 / 34 | 3 | 37s |  |
| Crypto/Mod/OsRandom.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/OsRandom__Lin.cp | проверен | 0 / 0 / 0 | 2 | 1s |  |
| Crypto/Mod/OsRandom__Win.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/PKCS1.cp | проверен | 121 / 15 / 104 | 0 | 155s |  |
| Crypto/Mod/PKCS8.cp | проверен | 141 / 47 / 35 | 4 | 159s |  |
| Crypto/Mod/PSS.cp | проверен | 163 / 7 / 193 | 0 | 151s |  |
| Crypto/Mod/Primes.cp | проверен | 16 / 1 / 3 | 8 | 100s |  |
| Crypto/Mod/RSA.cp | проверен | 178 / 15 / 52 | 0 | 33s |  |
| Crypto/Mod/SHA1.cp | проверен | 0 / 16 / 171 | 3 | 156s |  |
| Crypto/Mod/SHA256.cp | проверен | 0 / 1 / 108 | 6 | 154s |  |
| Crypto/Mod/SHA3.cp | проверен | 5 / 3 / 1 | 4 | 1s |  |
| Crypto/Mod/SHA384.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/SHA512.cp | проверен | 141 / 2 / 131 | 1 | 154s |  |
| Crypto/Mod/SLHDSA.cp | проверен | 394 / 60 / 102 | 27 | 153s |  |
| Crypto/Mod/Sha512Sse.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/SigState.cp | проверен | 112 / 20 / 9 | 2 | 16s |  |
| Crypto/Mod/TCPServices.cp | проверен | 16 / 5 / 7 | 3 | 23s |  |
| Crypto/Mod/TLS.cp | проверен | 32 / 1 / 329 | 328 | 154s |  |
| Crypto/Mod/TLSPush.cp | проверен | 107 / 26 / 20 | 8 | 29s |  |
| Crypto/Mod/TLSStream.cp | проверен | 7 / 4 / 3 | 5 | 2s |  |
| Crypto/Mod/Utils.cp | проверен | 332 / 122 / 59 | 1 | 127s |  |
| Crypto/Mod/X25519.cp | проверен | 146 / 5 / 13 | 0 | 154s |  |
| Crypto/Mod/X509.cp | проверен | 417 / 13 / 138 | 65 | 153s |  |
| Crypto/Mod/XMSS.cp | проверен | 483 / 32 / 59 | 19 | 163s |  |
| Crypto/Mod64/Arch.cp | проверен | 0 / 1 / 0 | 2 | 0s |  |
| Crypto_dev/Mod/Arch.cp | проверен | 33 / 3 / 26 | 4 | 51s |  |
| Crypto_dev/Mod/BigNumbers.cp | проверен | 80 / 12 / 148 | 8 | 153s |  |
| Crypto_dev/Mod/ChaCha20.cp | проверен | 31 / 4 / 13 | 3 | 1s |  |
| Crypto_dev/Mod/Ciphers.cp | проверен | 150 / 2 / 41 | 0 | 11s |  |
| Crypto_dev/Mod/Cnsa.cp | проверен | 14 / 2 / 7 | 0 | 2s |  |
| Crypto_dev/Mod/DH.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/EC.cp | проверен | 101 / 4 / 61 | 1 | 8s |  |
| Crypto_dev/Mod/ECDSA.cp | проверен | 72 / 5 / 70 | 2 | 7s |  |
| Crypto_dev/Mod/Ed25519.cp | проверен | 7 / 4 / 10 | 2 | 1s |  |
| Crypto_dev/Mod/Gcm.cp | проверен | 43 / 2 / 4 | 3 | 1s |  |
| Crypto_dev/Mod/HKDF.cp | проверен | 6 / 2 / 1 | 4 | 0s |  |
| Crypto_dev/Mod/HMAC.cp | проверен | 108 / 4 / 10 | 2 | 5s |  |
| Crypto_dev/Mod/Hashes.cp | проверен | 103 / 3 / 46 | 0 | 3s |  |
| Crypto_dev/Mod/HeapHist.cp | проверен | 13 / 5 / 5 | 4 | 24s |  |
| Crypto_dev/Mod/Hosts.cp | проверен | 48 / 33 / 5 | 1 | 48s |  |
| Crypto_dev/Mod/LMS.cp | проверен | 104 / 21 / 228 | 5 | 154s |  |
| Crypto_dev/Mod/LMSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSA.cp | проверен | 78 / 10 / 115 | 16 | 158s |  |
| Crypto_dev/Mod/MLDSACerts.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSAData.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/MLKEM.cp | проверен | 43 / 8 / 50 | 11 | 142s |  |
| Crypto_dev/Mod/MLKEMData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/O35.cp | проверен | 19 / 5 / 31 | 6 | 156s |  |
| Crypto_dev/Mod/O35Data.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/Ocsp.cp | проверен | 10 / 1 / 5 | 6 | 115s |  |
| Crypto_dev/Mod/OcspAia.cp | проверен | 46 / 4 / 10 | 8 | 159s |  |
| Crypto_dev/Mod/OcspAiaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OcspData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OsRandom.cp | проверен | 26 / 2 / 3 | 0 | 19s |  |
| Crypto_dev/Mod/PKCS1.cp | проверен | 40 / 2 / 3 | 0 | 1s |  |
| Crypto_dev/Mod/PKCS8.cp | проверен | 26 / 9 / 8 | 19 | 6s |  |
| Crypto_dev/Mod/PKCS8Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/PRF.cp | проверен | 28 / 2 / 2 | 1 | 1s |  |
| Crypto_dev/Mod/PSS.cp | проверен | 35 / 3 / 17 | 2 | 1s |  |
| Crypto_dev/Mod/RSA.cp | проверен | 17 / 0 / 8 | 0 | 5s |  |
| Crypto_dev/Mod/SHA512.cp | проверен | 69 / 3 / 12 | 2 | 22s |  |
| Crypto_dev/Mod/SLHDSA.cp | проверен | 26 / 9 / 39 | 22 | 66s |  |
| Crypto_dev/Mod/SLHDSAData.cp | проверен | 0 / 0 / 0 | 0 | 6s |  |
| Crypto_dev/Mod/SlhCerts.cp | проверен | 128 / 11 / 318 | 1 | 158s |  |
| Crypto_dev/Mod/TLS.cp | проверен | 33 / 2 / 7 | 0 | 26s |  |
| Crypto_dev/Mod/TLS13.cp | проверен | 135 / 2 / 4 | 0 | 19s |  |
| Crypto_dev/Mod/TLS13Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TLSServer.cp | проверен | 2 / 0 / 2 | 1 | 32s |  |
| Crypto_dev/Mod/TLSWeb.cp | проверен | 33 / 4 / 10 | 3 | 55s |  |
| Crypto_dev/Mod/Timing.cp | проверен | 29 / 1 / 9 | 0 | 10s |  |
| Crypto_dev/Mod/TlsMem.cp | проверен | 8 / 3 / 19 | 4 | 73s |  |
| Crypto_dev/Mod/TlsMlDsa.cp | проверен | 6 / 2 / 7 | 11 | 142s |  |
| Crypto_dev/Mod/TlsMlDsaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TlsPush.cp | проверен | 75 / 5 / 211 | 13 | 153s |  |
| Crypto_dev/Mod/TlsResume.cp | проверен | 37 / 6 / 133 | 42 | 153s |  |
| Crypto_dev/Mod/TlsSlh.cp | проверен | 2 / 1 / 2 | 8 | 37s |  |
| Crypto_dev/Mod/X25519.cp | проверен | 65 / 3 / 5 | 0 | 16s |  |
| Crypto_dev/Mod/X509.cp | проверен | 39 / 0 / 13 | 8 | 26s |  |
| Crypto_dev/Mod/X509Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Modern.cp | проверен | 7 / 0 / 10 | 0 | 1s |  |
| Crypto_dev/Mod/X509ModernData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Slh.cp | проверен | 56 / 9 / 22 | 2 | 56s |  |
| Crypto_dev/Mod/X509SlhData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/XMSS.cp | проверен | 293 / 29 / 175 | 8 | 141s |  |
| Crypto_dev/Mod/XMSSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Ctl/Mod/ADODB.cp | проверен | 0 / 0 / 0 | 370 | 94s |  |
| Ctl/Mod/Access9.cp | проверен | 0 / 0 / 0 | 3976 | 93s |  |
| Ctl/Mod/C.cp | заблокирован | field WinOleAut.EXCEPINFO.pfnDeferredFillIn has an unsupported type: unknown type 'EXCEPINFO' |  |  |  |
| Ctl/Mod/DAO36.cp | проверен | 0 / 0 / 0 | 544 | 92s |  |
| Ctl/Mod/Excel9.cp | проверен | 0 / 0 / 0 | 7110 | 98s |  |
| Ctl/Mod/Graph9.cp | проверен | 0 / 0 / 0 | 1066 | 94s |  |
| Ctl/Mod/MSForms.cp | проверен | 0 / 0 / 0 | 1444 | 96s |  |
| Ctl/Mod/Office.cp | проверен | 0 / 0 / 0 | 1401 | 92s |  |
| Ctl/Mod/OfficeBinder.cp | проверен | 0 / 0 / 0 | 75 | 95s |  |
| Ctl/Mod/Outlook9.cp | проверен | 0 / 0 / 0 | 1999 | 94s |  |
| Ctl/Mod/PowerPoint9.cp | проверен | 0 / 0 / 0 | 2525 | 92s |  |
| Ctl/Mod/StdType.cp | проверен | 0 / 0 / 0 | 12 | 95s |  |
| Ctl/Mod/T.cp | проверен | 5 / 3 / 9 | 147 | 98s |  |
| Ctl/Mod/VBIDE.cp | проверен | 0 / 0 / 0 | 256 | 94s |  |
| Ctl/Mod/Word9.cp | проверен | 0 / 0 / 0 | 5092 | 94s |  |
| Demo/Mod64/ExternalVariable.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Demo/Mod64/FixCFloatWin.cp | проверен | 12 / 1 / 6 | 3 | 22s |  |
| Demo/Mod64/FixCFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/FixCFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/MD5.cp | проверен | 18 / 4 / 70 | 2 | 58s | GUI |
| Demo/Mod64/Parameters.cp | проверен | 12 / 1 / 2 | 0 | 1s | GUI |
| Demo/ModActive/Ants.cp | проверен | 58 / 25 / 434 | 45 | 156s | GUI |
| Demo/ModActive/Barber.cp | проверен | 141 / 7 / 6 | 0 | 2s |  |
| Demo/ModActive/Boring.cp | проверен | 23 / 1 / 7 | 0 | 2s |  |
| Demo/ModActive/Buffer.cp | проверен | 80 / 4 / 5 | 0 | 2s |  |
| Demo/ModActive/Group.cp | проверен | 24 / 5 / 7 | 0 | 1s |  |
| Demo/ModActive/ModuleMonitor.cp | проверен | 106 / 4 / 9 | 0 | 3s |  |
| Demo/ModActive/Philo.cp | проверен | 40 / 3 / 9 | 0 | 2s |  |
| Demo/ModActive/PingPong.cp | проверен | 17 / 2 / 7 | 0 | 4s |  |
| Demo/ModActive/Pipeline.cp | проверен | 52 / 4 / 14 | 0 | 9s |  |
| Demo/ModActive/ReaderWriter.cp | проверен | 58 / 7 / 13 | 0 | 3s |  |
| Demo/ModActive/SelectTimeout.cp | проверен | 25 / 0 / 3 | 0 | 1s |  |
| Demo/ModActive/Sieve.cp | проверен | 20 / 2 / 8 | 0 | 2s |  |
| Demo/ModActive/Support.cp | проверен | 0 / 0 / 3 | 0 | 1s |  |
| Demo/ModActive/WorkerPool.cp | проверен | 37 / 2 / 8 | 0 | 5s |  |
| Demo_dev/Mod/Examples.cp | проверен | 6 / 0 / 3 | 0 | 1s |  |
| Demo_dev/Mod/Gui.cp | проверен | 91 / 7 / 12 | 0 | 4s |  |
| Dev/Mod/AlienTool.cp | проверен | 5 / 1 / 1 | 2 | 4s | GUI |
| Dev/Mod/Analyzer.cp | проверен | 54 / 8 / 43 | 48 | 143s | GUI |
| Dev/Mod/BootLinker.cp | проверен | 11 / 7 / 10 | 3 | 29s |  |
| Dev/Mod/Browser.cp | проверен | 45 / 19 / 6 | 43 | 154s | GUI |
| Dev/Mod/CPB.cp | проверен | 152 / 57 / 241 | 48 | 154s |  |
| Dev/Mod/CPC486.cp | проверен | 109 / 36 / 281 | 77 | 153s |  |
| Dev/Mod/CPCamd64.cp | проверен | 206 / 51 / 401 | 85 | 155s |  |
| Dev/Mod/CPE.cp | проверен | 73 / 82 / 206 | 37 | 154s |  |
| Dev/Mod/CPH.cp | проверен | 27 / 7 / 6 | 11 | 34s |  |
| Dev/Mod/CPL486.cp | проверен | 115 / 56 / 160 | 45 | 153s |  |
| Dev/Mod/CPLamd64.cp | проверен | 43 / 31 / 58 | 51 | 138s |  |
| Dev/Mod/CPM.cp | проверен | 91 / 86 / 238 | 19 | 154s | GUI |
| Dev/Mod/CPP.cp | проверен | 69 / 10 / 92 | 26 | 154s |  |
| Dev/Mod/CPS.cp | проверен | 3 / 0 / 3 | 3 | 5s |  |
| Dev/Mod/CPT.cp | проверен | 58 / 16 / 6 | 46 | 156s |  |
| Dev/Mod/CPUnwind.cp | проверен | 28 / 9 / 3 | 0 | 8s |  |
| Dev/Mod/CPV486.cp | проверен | 45 / 14 / 44 | 49 | 154s |  |
| Dev/Mod/CPVamd64.cp | проверен | 46 / 14 / 44 | 51 | 154s |  |
| Dev/Mod/Chmod__Fbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Lin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Nbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Obsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Cmds.cp | проверен | 26 / 2 / 2 | 5 | 47s | GUI |
| Dev/Mod/Commanders.cp | проверен | 26 / 2 / 18 | 72 | 125s | GUI |
| Dev/Mod/Compiler.cp | проверен | 3 / 1 / 15 | 26 | 128s | GUI |
| Dev/Mod/Compiler64.cp | проверен | 3 / 1 / 15 | 26 | 129s | GUI |
| Dev/Mod/Debug.cp | проверен | 19 / 8 / 16 | 95 | 128s | GUI |
| Dev/Mod/Decoder386.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Dev/Mod/Dependencies.cp | проверен | 79 / 16 / 92 | 115 | 153s | GUI |
| Dev/Mod/HeapSpy.cp | проверен | 9 / 5 / 3 | 55 | 11s | GUI |
| Dev/Mod/Inspector.cp | проверен | 11 / 1 / 0 | 24 | 8s | GUI |
| Dev/Mod/Librarian.cp | проверен | 6 / 2 / 2 | 3 | 1s |  |
| Dev/Mod/LinkChk.cp | проверен | 9 / 3 / 13 | 10 | 45s | GUI |
| Dev/Mod/Linker.cp | проверен | 53 / 33 / 38 | 31 | 154s |  |
| Dev/Mod/Linker1.cp | проверен | 0 / 0 / 0 | 11 | 5s |  |
| Dev/Mod/LnkBase.cp | проверен | 73 / 59 / 21 | 17 | 155s |  |
| Dev/Mod/LnkLoad.cp | проверен | 35 / 20 / 9 | 16 | 7s |  |
| Dev/Mod/LnkLoad64.cp | проверен | 44 / 20 / 7 | 17 | 24s |  |
| Dev/Mod/LnkResources.cp | проверен | 52 / 21 / 15 | 13 | 157s |  |
| Dev/Mod/LnkWriteElf.cp | проверен | 22 / 17 / 40 | 21 | 130s |  |
| Dev/Mod/LnkWriteElf64.cp | проверен | 129 / 16 / 192 | 1 | 120s |  |
| Dev/Mod/LnkWriteElfStatic.cp | проверен | 30 / 17 / 50 | 2 | 63s |  |
| Dev/Mod/LnkWritePe.cp | проверен | 29 / 18 / 25 | 14 | 96s |  |
| Dev/Mod/Markers.cp | проверен | 55 / 10 / 32 | 58 | 94s | GUI |
| Dev/Mod/ModMap.cp | проверен | 12 / 1 / 11 | 2 | 1s |  |
| Dev/Mod/MsgSpy.cp | проверен | 2 / 2 / 0 | 345 | 93s | GUI |
| Dev/Mod/Packer.cp | проверен | 17 / 4 / 9 | 10 | 119s | GUI |
| Dev/Mod/Profiler.cp | проверен | 37 / 26 / 8 | 14 | 120s | GUI |
| Dev/Mod/Profiler__Lin.cp | проверен | 0 / 1 / 1 | 8 | 1s |  |
| Dev/Mod/Profiler__Win.cp | проверен | 0 / 0 / 3 | 0 | 59s |  |
| Dev/Mod/RBrowser.cp | проверен | 20 / 10 / 32 | 16 | 116s | GUI |
| Dev/Mod/References.cp | проверен | 6 / 3 / 17 | 6 | 104s | GUI |
| Dev/Mod/Search.cp | проверен | 8 / 2 / 4 | 9 | 16s | GUI |
| Dev/Mod/Selectors.cp | проверен | 289 / 7 / 36 | 36 | 113s | GUI |
| Dev/Mod/SubTool.cp | проверен | 1 / 0 / 6 | 4 | 7s | GUI |
| Dev/Mod64/Compiler.cp | проверен | 0 / 0 / 0 | 0 | 0s | GUI |
| Dev/Mod64/HeapSpy.cp | проверен | 9 / 5 / 3 | 56 | 12s | GUI |
| Dev/Mod64/Profiler__Win.cp | заблокирован | `SIZE` записи в константе: раскладка записей CP не моделируется — SIZE of this type is not supported in a constant expression |  |  |  |
| Dev_dev/Mod/CCallVar.cp | проверен | 6 / 17 / 0 | 0 | 0s |  |
| Dev_dev/Mod/CFloat.cp | проверен | 0 / 0 / 0 | 8 | 0s |  |
| Dev_dev/Mod/Odc.cp | проверен | 149 / 33 / 62 | 28 | 143s | GUI |
| Dev_dev/Mod/OdcStdTest.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Dev_dev/Mod/OdcTest.cp | проверен | 106 / 2 / 113 | 8 | 160s | GUI |
| Dev_dev/Mod/OpenArr.cp | проверен | 32 / 0 / 0 | 22 | 16s |  |
| Dev_dev/Mod/ProfLin.cp | проверен | 24 / 3 / 17 | 9 | 67s |  |
| Dev_dev/Mod/ProfLinBench.cp | проверен | 6 / 0 / 14 | 1 | 79s |  |
| Dev_dev/Mod/ProfMap.cp | проверен | 5 / 0 / 2 | 0 | 3s |  |
| Dev_dev/Mod/PtrInit.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Dev_dev/Mod/PushInt.cp | проверен | 0 / 1 / 1 | 4 | 1s |  |
| Dev_dev/Mod/Select.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Mod64/CFloatWin.cp | проверен | 0 / 0 / 0 | 5 | 0s |  |
| Dev_dev/Mod64/CFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Mod64/CFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Reject/TasksCtxCopy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksCtxVar.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksExclusiveCall.cp | проверен | 1 / 1 / 0 | 0 | 0s |  |
| Fbsd/Mod/Backends.cp | проверен | 50 / 25 / 50 | 17 | 154s | GUI |
| Fbsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 16s | GUI |
| Fbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Fbsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Fbsd/Mod/Dialog.cp | проверен | 46 / 1 / 2 | 21 | 48s | GUI |
| Fbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Fbsd/Mod/Files.cp | проверен | 110 / 29 / 22 | 45 | 81s |  |
| Fbsd/Mod/Fonts.cp | проверен | 21 / 6 / 6 | 17 | 12s | GUI |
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
| Fbsd/Mod/Init.cp | проверен | 3 / 0 / 1 | 3 | 48s | GUI |
| Fbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 10s |  |
| Fbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Fbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Kernel.cp | проверен | 44 / 12 / 29 | 14 | 34s |  |
| Fbsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Fbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Mechanisms.cp | проверен | 71 / 18 / 280 | 8 | 153s | GUI |
| Fbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/PackedFiles.cp | проверен | 92 / 34 / 28 | 17 | 56s |  |
| Fbsd/Mod/Ports.cp | проверен | 120 / 33 / 102 | 10 | 154s | GUI |
| Fbsd/Mod/RastersPng.cp | проверен | 39 / 7 / 14 | 5 | 46s | GUI |
| Fbsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 7s |  |
| Fbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fig/Mod/Basic.cp | проверен | 293 / 30 / 202 | 54 | 153s | GUI |
| Fig/Mod/Cmds.cp | проверен | 71 / 3 / 11 | 16 | 56s | GUI |
| Fig/Mod/Models.cp | проверен | 156 / 29 / 26 | 81 | 115s | GUI |
| Fig/Mod/Points.cp | проверен | 69 / 6 / 2 | 21 | 19s | GUI |
| Fig/Mod/Views.cp | проверен | 138 / 4 / 45 | 90 | 151s | GUI |
| Form/Mod/Cmds.cp | проверен | 59 / 5 / 39 | 10 | 154s | GUI |
| Form/Mod/Controllers.cp | проверен | 74 / 22 / 52 | 61 | 96s | GUI |
| Form/Mod/Gen.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Form/Mod/Models.cp | проверен | 62 / 14 / 19 | 25 | 108s | GUI |
| Form/Mod/Views.cp | проверен | 62 / 7 / 11 | 27 | 10s | GUI |
| Gl3d/Mod/Audio.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/AudioSynth.cp | проверен | 7 / 5 / 0 | 9 | 2s |  |
| Gl3d/Mod/Bench.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Gl3d/Mod/City0.cp | проверен | 11 / 24 / 7 | 17 | 40s |  |
| Gl3d/Mod/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Glf.cp | проверен | 0 / 0 / 0 | 20 | 0s |  |
| Gl3d/Mod/Glx.cp | проверен | 0 / 23 / 6 | 1 | 1s |  |
| Gl3d/Mod/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/Sdl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Test.cp | проверен | 8 / 1 / 1 | 3 | 1s |  |
| Gl3d/Mod/Win.cp | проверен | 40 / 24 / 15 | 7 | 16s |  |
| Gl3d/ModActive/City0Gui.cp | проверен | 3 / 1 / 12 | 10 | 84s |  |
| Gl3d/ModActive/Sky.cp | проверен | 5 / 0 / 2 | 5 | 0s |  |
| Gl3d/ModActive/Traffic.cp | проверен | 52 / 41 / 43 | 45 | 154s |  |
| Gl3d/ModActive/TrafficGui.cp | проверен | 0 / 0 / 0 | 38 | 52s |  |
| Gl3d/ModWin/Audio.cp | проверен | 14 / 2 / 3 | 6 | 86s |  |
| Gl3d/ModWin/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/Glf.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Gl3d/ModWin/Glx.cp | проверен | 0 / 5 / 1 | 3 | 48s |  |
| Gl3d/ModWin/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/ModWin/Sdl.cp | проверен | 0 / 0 / 0 | 1 | 10s |  |
| Gl3d/ModWin/Win.cp | проверен | 14 / 4 / 7 | 19 | 134s |  |
| Gl3d_dev/Mod/Audio.cp | проверен | 3 / 1 / 0 | 18 | 0s |  |
| Gl3d_dev/ModActive/Traffic.cp | проверен | 30 / 1 / 54 | 0 | 155s |  |
| Gl3d_dev/ModWin/Win.cp | заблокирован | процедура импорта `Win.Scancode` отброшена в заглушке (тип параметра) |  |  |  |
| Iface/Mod/Ifaces.cp | проверен | 18 / 2 / 4 | 0 | 21s |  |
| Json/Mod/Api.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Json/Mod/Base.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Json/Mod/Bench.cp | проверен | 9 / 1 / 5 | 3 | 2s |  |
| Json/Mod/Dom.cp | проверен | 40 / 6 / 117 | 17 | 47s |  |
| Json/Mod/Examples.cp | проверен | 17 / 2 / 16 | 8 | 94s |  |
| Json/Mod/Native.cp | проверен | 28 / 17 / 12 | 13 | 96s |  |
| Json/Mod/Test.cp | проверен | 9 / 1 / 5 | 3 | 1s |  |
| Json/Mod/TestDispatch.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Json/Mod/Write.cp | проверен | 91 / 25 / 9 | 24 | 5s |  |
| Kprobe_dev/Mod/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/B.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Db.cp | проверен | 129 / 178 / 18 | 19 | 110s |  |
| Kv/ModActive/Fault.cp | проверен | 189 / 40 / 27 | 0 | 39s |  |
| Kv/ModActive/Lin.cp | проверен | 12 / 5 / 3 | 2 | 0s |  |
| Kv/ModActive/Pages.cp | проверен | 189 / 35 / 25 | 0 | 147s |  |
| Kv/ModActive/Store.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Tree.cp | проверен | 265 / 88 / 187 | 25 | 153s |  |
| Kv_dev/Mod/Basic.cp | проверен | 55 / 4 / 44 | 6 | 7s |  |
| Kv_dev/Mod/Bench.cp | проверен | 59 / 4 / 34 | 0 | 39s |  |
| Kv_dev/Mod/Crash.cp | проверен | 22 / 1 / 24 | 2 | 64s |  |
| Kv_dev/Mod/Model.cp | проверен | 73 / 20 / 30 | 3 | 55s |  |
| Kv_dev/Mod/Tasks.cp | проверен | 41 / 7 / 36 | 6 | 13s |  |
| Kv_dev/Mod/Tree.cp | проверен | 0 / 1 / 184 | 2 | 176s |  |
| Lin/Mod/Backends.cp | проверен | 78 / 22 / 19 | 14 | 150s | GUI |
| Lin/Mod/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 9 | 2s | GUI |
| Lin/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Lin/Mod/Dates.cp | проверен | 11 / 0 / 8 | 2 | 1s |  |
| Lin/Mod/Dialog.cp | проверен | 46 / 1 / 2 | 21 | 43s | GUI |
| Lin/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Lin/Mod/Fenv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/FileDrops.cp | проверен | 1 / 0 / 0 | 2 | 0s | GUI |
| Lin/Mod/Files.cp | проверен | 111 / 29 / 25 | 45 | 84s |  |
| Lin/Mod/Files64.cp | проверен | 96 / 27 / 18 | 44 | 44s |  |
| Lin/Mod/Fonts.cp | проверен | 21 / 6 / 6 | 17 | 9s | GUI |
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
| Lin/Mod/Init.cp | проверен | 3 / 0 / 1 | 3 | 35s | GUI |
| Lin/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 13s |  |
| Lin/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Lin/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Kernel.cp | проверен | 52 / 12 / 39 | 15 | 33s |  |
| Lin/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Lin/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Mechanisms.cp | проверен | 74 / 18 / 277 | 8 | 153s | GUI |
| Lin/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/PackedFiles.cp | проверен | 92 / 34 / 28 | 17 | 52s |  |
| Lin/Mod/Ports.cp | проверен | 78 / 11 / 11 | 22 | 73s | GUI |
| Lin/Mod/PrintPorts.cp | проверен | 49 / 11 / 47 | 8 | 124s | GUI |
| Lin/Mod/Printers.cp | проверен | 22 / 3 / 46 | 12 | 160s | GUI |
| Lin/Mod/RastersPng.cp | проверен | 43 / 7 / 14 | 5 | 38s | GUI |
| Lin/Mod/Registry.cp | проверен | 4 / 0 / 1 | 13 | 9s |  |
| Lin/Mod/Rt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Backends.cp | проверен | 78 / 22 / 19 | 14 | 130s | GUI |
| Lin/Mod64/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Files.cp | проверен | 109 / 28 / 25 | 47 | 86s |  |
| Lin/Mod64/Files64.cp | проверен | 96 / 27 / 18 | 44 | 47s |  |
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
| Lin/Mod64/Kernel.cp | проверен | 61 / 14 / 38 | 17 | 11s |  |
| Lin/Mod64/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64Active/Kernel.cp | проверен | 62 / 30 / 46 | 24 | 27s |  |
| Lin/Mod64Active/Os.cp | проверен | 18 / 0 / 13 | 22 | 2s |  |
| Lin/ModActive/Console.cp | проверен | 55 / 29 / 10 | 12 | 9s |  |
| Lin/ModActive/Init.cp | проверен | 3 / 0 / 1 | 3 | 37s | GUI |
| Lin/ModActive/Kernel.cp | проверен | 53 / 28 / 47 | 22 | 37s |  |
| Lin/ModActive/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/ModActive/Os.cp | проверен | 18 / 0 / 13 | 22 | 2s |  |
| Lin/ModActive/Pace.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/ModActive/Threads.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin_dev/Mod/Files.cp | проверен | 29 / 2 / 13 | 9 | 2s |  |
| Lin_dev/Mod/ForeignNew.cp | проверен | 11 / 0 / 0 | 3 | 0s |  |
| Lin_dev/Mod/TrapChain.cp | проверен | 0 / 12 / 0 | 1 | 2s |  |
| Lin_dev/Mod/WaylandProbe.cp | проверен | 0 / 0 / 1 | 4 | 1s | GUI |
| Mdi/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 7s |  |
| Mdi/Mod/Init.cp | проверен | 0 / 0 / 0 | 2 | 17s |  |
| Mdi/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Mdi/Mod/Menus.cp | проверен | 0 / 2 / 0 | 61 | 115s | GUI |
| Mdi/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 23s | GUI |
| Mdi/Mod64/Config.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Mdi/Mod64/Init.cp | проверен | 0 / 0 / 0 | 2 | 16s |  |
| Mdi/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 6s |  |
| Mdi/Mod64/Menus.cp | проверен | 1 / 3 / 8 | 60 | 146s | GUI |
| Mdi/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 30s | GUI |
| Nbsd/Mod/Backends.cp | проверен | 52 / 27 / 46 | 17 | 153s | GUI |
| Nbsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 16s | GUI |
| Nbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Nbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Nbsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Nbsd/Mod/Dialog.cp | проверен | 46 / 1 / 2 | 21 | 48s | GUI |
| Nbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Nbsd/Mod/Files.cp | проверен | 110 / 29 / 22 | 45 | 82s |  |
| Nbsd/Mod/Files64.cp | проверен | 80 / 22 / 23 | 44 | 41s |  |
| Nbsd/Mod/Fonts.cp | проверен | 21 / 6 / 6 | 17 | 12s | GUI |
| Nbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 2s |  |
| Nbsd/Mod/Init.cp | проверен | 3 / 0 / 1 | 3 | 47s | GUI |
| Nbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 10s |  |
| Nbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Nbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Kernel.cp | проверен | 42 / 12 / 31 | 14 | 41s |  |
| Nbsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Nbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Mechanisms.cp | проверен | 35 / 4 / 330 | 8 | 154s | GUI |
| Nbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/PackedFiles.cp | проверен | 92 / 34 / 28 | 17 | 50s |  |
| Nbsd/Mod/Ports.cp | проверен | 115 / 29 / 111 | 10 | 153s | GUI |
| Nbsd/Mod/RastersPng.cp | проверен | 39 / 7 / 14 | 5 | 47s | GUI |
| Nbsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 7s |  |
| Nbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Backends.cp | проверен | 52 / 27 / 46 | 17 | 154s | GUI |
| Obsd/Mod/Clipboard.cp | проверен | 0 / 0 / 0 | 6 | 15s | GUI |
| Obsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Obsd/Mod/Dates.cp | проверен | 11 / 0 / 7 | 2 | 0s |  |
| Obsd/Mod/Dialog.cp | проверен | 46 / 1 / 2 | 21 | 51s | GUI |
| Obsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Obsd/Mod/Files.cp | проверен | 110 / 29 / 22 | 45 | 86s |  |
| Obsd/Mod/Files64.cp | проверен | 80 / 22 / 23 | 44 | 43s |  |
| Obsd/Mod/Fonts.cp | проверен | 21 / 6 / 6 | 17 | 12s | GUI |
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
| Obsd/Mod/Init.cp | проверен | 3 / 0 / 1 | 3 | 48s | GUI |
| Obsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 11s |  |
| Obsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Kernel.cp | проверен | 42 / 12 / 31 | 15 | 29s |  |
| Obsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Obsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Mechanisms.cp | проверен | 35 / 4 / 330 | 8 | 155s | GUI |
| Obsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/PackedFiles.cp | проверен | 92 / 34 / 28 | 17 | 61s |  |
| Obsd/Mod/Ports.cp | проверен | 125 / 33 / 97 | 10 | 153s | GUI |
| Obsd/Mod/RastersPng.cp | проверен | 39 / 7 / 14 | 5 | 48s | GUI |
| Obsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 8s |  |
| Obsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obx/Mod/Actions.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Address0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Address1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Address2.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ascii.cp | проверен | 42 / 11 / 8 | 3 | 31s | GUI |
| Obx/Mod/BlackBox.cp | проверен | 325 / 23 / 7 | 39 | 52s | GUI |
| Obx/Mod/Buttons.cp | проверен | 184 / 3 / 31 | 21 | 153s | GUI |
| Obx/Mod/Calc.cp | проверен | 105 / 27 / 575 | 34 | 153s | GUI |
| Obx/Mod/Caps.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Cas0.cp | проверен | 20 / 4 / 12 | 0 | 1s |  |
| Obx/Mod/Cas1.cp | проверен | 7 / 1 / 1 | 3 | 0s |  |
| Obx/Mod/Cas2.cp | проверен | 14 / 5 / 18 | 0 | 1s |  |
| Obx/Mod/Comparables.cp | проверен | 0 / 0 / 20 | 0 | 1s |  |
| Obx/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/ContIter.cp | проверен | 5 / 0 / 1 | 0 | 1s | GUI |
| Obx/Mod/ControlShifter.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Controls.cp | проверен | 76 / 3 / 0 | 1 | 4s | GUI |
| Obx/Mod/Conv.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Count0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Count1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ctrls.cp | проверен | 52 / 7 / 141 | 40 | 153s | GUI |
| Obx/Mod/Cubes.cp | проверен | 363 / 3 / 4 | 1 | 135s | GUI |
| Obx/Mod/Db.cp | проверен | 7 / 0 / 1 | 2 | 7s | GUI |
| Obx/Mod/Dialog.cp | проверен | 4 / 8 / 9 | 0 | 25s |  |
| Obx/Mod/Fact.cp | проверен | 13 / 1 / 14 | 1 | 9s | GUI |
| Obx/Mod/FileTree.cp | проверен | 5 / 1 / 9 | 3 | 34s | GUI |
| Obx/Mod/FldCtrls.cp | проверен | 378 / 10 / 617 | 28 | 153s | GUI |
| Obx/Mod/Graphs.cp | проверен | 199 / 5 / 15 | 27 | 49s | GUI |
| Obx/Mod/Hello0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Hello1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/LabelLister.cp | проверен | 4 / 0 / 3 | 0 | 4s | GUI |
| Obx/Mod/Lines.cp | проверен | 69 / 12 / 4 | 38 | 96s | GUI |
| Obx/Mod/Links.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Lookup0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Lookup1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/MMerge.cp | проверен | 0 / 0 / 0 | 6 | 41s | GUI |
| Obx/Mod/Omosi.cp | проверен | 157 / 34 / 135 | 46 | 153s | GUI |
| Obx/Mod/Open0.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Open1.cp | проверен | 0 / 0 / 0 | 3 | 7s | GUI |
| Obx/Mod/Orders.cp | проверен | 53 / 15 / 28 | 4 | 85s | GUI |
| Obx/Mod/PDBRep0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep2.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/PDBRep3.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/PDBRep4.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ParCmd.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Patterns.cp | проверен | 125 / 1 / 8 | 0 | 3s | GUI |
| Obx/Mod/PhoneDB.cp | проверен | 10 / 1 / 2 | 0 | 0s |  |
| Obx/Mod/PhoneUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/PhoneUI1.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Pi.cp | проверен | 2 / 0 / 6 | 0 | 1s |  |
| Obx/Mod/Points.cp | проверен | 215 / 26 / 19 | 0 | 4s |  |
| Obx/Mod/Printables.cp | проверен | 0 / 0 / 8 | 0 | 0s |  |
| Obx/Mod/Random.cp | проверен | 3 / 1 / 0 | 0 | 0s |  |
| Obx/Mod/RatCalc.cp | проверен | 32 / 2 / 65 | 12 | 154s | GUI |
| Obx/Mod/Sample.cp | проверен | 3 / 3 / 0 | 0 | 0s |  |
| Obx/Mod/Scroll.cp | проверен | 1659 / 9 / 56 | 0 | 72s | GUI |
| Obx/Mod/Stores.cp | проверен | 55 / 4 / 17 | 0 | 7s |  |
| Obx/Mod/Sun.cp | проверен | 63 / 29 / 0 | 6 | 3s |  |
| Obx/Mod/TabViews.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Obx/Mod/Tabs.cp | проверен | 3 / 2 / 6 | 1 | 2s | GUI |
| Obx/Mod/Tickers.cp | проверен | 182 / 7 / 58 | 0 | 52s | GUI |
| Obx/Mod/Trap.cp | проверен | 0 / 0 / 2 | 0 | 0s | GUI |
| Obx/Mod/Twins.cp | проверен | 861 / 62 / 56 | 0 | 148s | GUI |
| Obx/Mod/UnitConv.cp | проверен | 0 / 3 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views0.cp | проверен | 0 / 1 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views1.cp | проверен | 44 / 1 / 0 | 0 | 1s | GUI |
| Obx/Mod/Views10.cp | проверен | 284 / 4 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views11.cp | проверен | 294 / 5 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views12.cp | проверен | 321 / 8 / 1 | 0 | 9s | GUI |
| Obx/Mod/Views13.cp | проверен | 86 / 10 / 1 | 23 | 3s | GUI |
| Obx/Mod/Views14.cp | проверен | 176 / 12 / 2 | 3 | 8s | GUI |
| Obx/Mod/Views2.cp | проверен | 154 / 1 / 0 | 0 | 5s | GUI |
| Obx/Mod/Views3.cp | проверен | 176 / 1 / 0 | 0 | 5s | GUI |
| Obx/Mod/Views4.cp | проверен | 253 / 1 / 0 | 0 | 8s | GUI |
| Obx/Mod/Views5.cp | проверен | 949 / 6 / 35 | 0 | 153s | GUI |
| Obx/Mod/Views6.cp | проверен | 944 / 6 / 207 | 0 | 153s | GUI |
| Obx/Mod/Visitor.cp | проверен | 20 / 11 / 0 | 0 | 1s |  |
| Obx/Mod/Wrappers.cp | проверен | 94 / 3 / 0 | 1 | 20s | GUI |
| Obx/Mod64Active/Actor12.cp | проверен | 13 / 5 / 5 | 0 | 3s |  |
| Obx/Mod64Active/Actor13.cp | проверен | 35 / 1 / 4 | 0 | 2s |  |
| Obx/Mod64Active/Actor14.cp | проверен | 146 / 11 / 5 | 0 | 5s |  |
| Obx/Mod64Active/Actor15.cp | проверен | 54 / 9 / 46 | 27 | 29s |  |
| Obx/Mod64Active/Actor16.cp | проверен | 256 / 108 / 1367 | 465 | 155s |  |
| Obx/Mod64Active/Ants.cp | проверен | 21 / 6 / 600 | 48 | 160s |  |
| Obx/Mod64Active/AntsNode.cp | проверен | 37 / 17 / 45 | 20 | 160s |  |
| Obx/Mod64Active/AntsView.cp | проверен | 104 / 14 / 53 | 14 | 153s | GUI |
| Obx/Mod64Active/Bank0.cp | проверен | 8 / 0 / 7 | 0 | 1s |  |
| Obx/Mod64Active/Bank1.cp | проверен | 39 / 11 / 3 | 0 | 2s |  |
| Obx/Mod64Active/Bank2.cp | проверен | 43 / 7 / 18 | 0 | 2s |  |
| Obx/Mod64Active/Bank3.cp | проверен | 30 / 4 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Bank4.cp | проверен | 6 / 0 / 0 | 5 | 0s |  |
| Obx/Mod64Active/Bank5.cp | проверен | 54 / 2 / 15 | 0 | 9s |  |
| Obx/Mod64Active/Bank6.cp | проверен | 19 / 0 / 12 | 0 | 7s |  |
| Obx/Mod64Active/BankCtx.cp | проверен | 89 / 4 / 6 | 0 | 2s |  |
| Obx/Mod64Active/BufCtx.cp | проверен | 315 / 7 / 28 | 0 | 13s |  |
| Obx/Mod64Active/Chan0.cp | проверен | 14 / 2 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Chan1.cp | проверен | 20 / 2 / 6 | 0 | 2s |  |
| Obx/Mod64Active/Chan2.cp | проверен | 5 / 2 / 8 | 0 | 1s |  |
| Obx/Mod64Active/City.cp | проверен | 2 / 15 / 549 | 256 | 163s |  |
| Obx/Mod64Active/CityMap.cp | проверен | 74 / 36 / 241 | 2 | 153s |  |
| Obx/Mod64Active/CityView.cp | проверен | 100 / 5 / 77 | 4 | 154s | GUI |
| Obx/Mod64Active/Computon.cp | проверен | 11 / 1 / 3 | 0 | 1s |  |
| Obx/Mod64Active/DownChan.cp | проверен | 50 / 0 / 9 | 0 | 4s |  |
| Obx/Mod64Active/DownCtx.cp | проверен | 90 / 1 / 10 | 0 | 3s |  |
| Obx/Mod64Active/Event0.cp | проверен | 37 / 2 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Event1.cp | проверен | 92 / 17 / 14 | 0 | 9s |  |
| Obx/Mod64Active/Event2.cp | проверен | 44 / 5 / 12 | 0 | 4s |  |
| Obx/Mod64Active/Event3.cp | проверен | 53 / 4 / 6 | 0 | 3s |  |
| Obx/Mod64Active/Event4.cp | проверен | 29 / 1 / 5 | 0 | 2s |  |
| Obx/Mod64Active/Event5.cp | проверен | 108 / 26 / 16 | 1 | 49s |  |
| Obx/Mod64Active/File.cp | проверен | 6 / 3 / 0 | 4 | 0s |  |
| Obx/Mod64Active/Kv0.cp | проверен | 0 / 1 / 2 | 2 | 0s |  |
| Obx/Mod64Active/Kv1.cp | проверен | 32 / 8 / 33 | 2 | 93s |  |
| Obx/Mod64Active/Kv2.cp | проверен | 0 / 0 / 3 | 4 | 0s |  |
| Obx/Mod64Active/Life.cp | проверен | 80 / 63 / 48 | 55 | 175s |  |
| Obx/Mod64Active/LifeView.cp | проверен | 130 / 0 / 11 | 4 | 116s | GUI |
| Obx/Mod64Active/Once.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Obx/Mod64Active/PipeCtx.cp | проверен | 54 / 2 / 13 | 0 | 6s |  |
| Obx/Mod64Active/Proto0.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Restart.cp | проверен | 8 / 1 / 5 | 1 | 2s |  |
| Obx/Mod64Active/Select0.cp | проверен | 11 / 0 / 5 | 0 | 0s |  |
| Obx/Mod64Active/Stm0.cp | проверен | 5 / 0 / 0 | 3 | 1s |  |
| Obx/Mod64Active/Stm1.cp | проверен | 0 / 0 / 2 | 3 | 0s |  |
| Obx/Mod64Active/Stm2.cp | проверен | 4 / 0 / 2 | 4 | 0s |  |
| Obx/Mod64Active/Tasks0.cp | проверен | 3 / 1 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks1.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks2.cp | проверен | 120 / 7 / 6 | 0 | 3s |  |
| Obx/Mod64Active/Tasks3.cp | проверен | 15 / 0 / 3 | 0 | 0s |  |
| Obx/Mod64Active/Tasks4.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod64Active/Traffic.cp | проверен | 27 / 25 / 794 | 92 | 164s |  |
| Obx/Mod64Active/TrafficBld.cp | проверен | 43 / 14 / 115 | 0 | 68s |  |
| Obx/Mod64Active/TrafficBus.cp | проверен | 20 / 18 / 0 | 3 | 1s |  |
| Obx/Mod64Active/TrafficCity.cp | проверен | 28 / 37 / 145 | 28 | 153s |  |
| Obx/Mod64Active/TrafficDem.cp | проверен | 36 / 16 / 32 | 1 | 44s |  |
| Obx/Mod64Active/TrafficLc.cp | проверен | 16 / 17 / 0 | 1 | 32s |  |
| Obx/Mod64Active/TrafficMap.cp | проверен | 127 / 30 / 414 | 4 | 154s |  |
| Obx/Mod64Active/TrafficPed.cp | проверен | 129 / 123 / 26 | 6 | 101s |  |
| Obx/Mod64Active/TrafficView.cp | проверен | 115 / 19 / 66 | 2 | 154s | GUI |
| Obx/Mod64Active/WebApp.cp | проверен | 52 / 8 / 52 | 0 | 11s |  |
| Obx/Mod64Active/WebElm.cp | проверен | 318 / 7 / 9 | 1 | 9s |  |
| Obx/Mod64Active/WebForm.cp | проверен | 52 / 0 / 2 | 0 | 5s |  |
| Obx/Mod64Active/WebFormWin.cp | проверен | 50 / 17 / 10 | 13 | 59s | GUI |
| Obx/Mod64Active/WebMulti.cp | проверен | 106 / 3 / 5 | 2 | 7s |  |
| Obx/Mod64Active/Work0.cp | проверен | 0 / 0 / 2 | 1 | 1s |  |
| Obx_dev/Mod/Ifaces.cp | проверен | 35 / 28 / 3 | 0 | 1s |  |
| Obx_dev/Mod/IfacesUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Obx_dev/Mod/Sun.cp | проверен | 0 / 2 / 0 | 11 | 0s |  |
| Obx_dev/Mod/Visitor.cp | проверен | 27 / 14 / 1 | 0 | 1s |  |
| Obx_dev/Mod64/Ants.cp | проверен | 10 / 0 / 99 | 21 | 155s |  |
| Obx_dev/Mod64/AntsGui.cp | проверен | 3 / 0 / 1 | 7 | 1s |  |
| Obx_dev/Mod64/City.cp | проверен | 1 / 8 / 18 | 22 | 102s |  |
| Obx_dev/Mod64/CityFile.cp | проверен | 0 / 0 / 5 | 0 | 1s |  |
| Obx_dev/Mod64/CityGui.cp | проверен | 0 / 0 / 3 | 3 | 2s |  |
| Obx_dev/Mod64/CityMap.cp | проверен | 39 / 26 / 83 | 16 | 153s |  |
| Obx_dev/Mod64/CitySnap.cp | проверен | 10 / 31 / 61 | 7 | 168s |  |
| Obx_dev/Mod64/Events.cp | проверен | 9 / 0 / 0 | 0 | 1s |  |
| Obx_dev/Mod64/Life.cp | проверен | 36 / 5 / 51 | 8 | 153s |  |
| Obx_dev/Mod64/LifeFile.cp | проверен | 3 / 0 / 3 | 0 | 3s |  |
| Obx_dev/Mod64/LifeGui.cp | проверен | 0 / 0 / 1 | 2 | 1s |  |
| Obx_dev/Mod64/LifeNet.cp | проверен | 11 / 4 / 14 | 8 | 73s |  |
| Obx_dev/Mod64/LifeSnap.cp | проверен | 3 / 2 / 0 | 4 | 73s |  |
| Obx_dev/Mod64/Traffic.cp | проверен | 68 / 2 / 104 | 44 | 154s |  |
| Obx_dev/Mod64/TrafficCity.cp | проверен | 10 / 2 / 20 | 6 | 69s |  |
| Obx_dev/Mod64/TrafficCityFile.cp | проверен | 0 / 0 / 6 | 0 | 1s |  |
| Obx_dev/Mod64/TrafficGui.cp | проверен | 0 / 0 / 1 | 2 | 0s |  |
| Obx_dev/Mod64/TrafficTransit.cp | проверен | 53 / 22 / 120 | 18 | 155s |  |
| Obx_dev/Mod64/WebApp.cp | проверен | 11 / 5 / 19 | 3 | 105s |  |
| Obx_dev/Mod64/WebElm.cp | проверен | 43 / 8 / 40 | 3 | 157s |  |
| Obx_dev/Mod64/WebForm.cp | проверен | 9 / 5 / 77 | 5 | 154s |  |
| Obx_dev/Mod64/WebFormWin.cp | проверен | 23 / 1 / 24 | 0 | 16s | GUI |
| Obx_dev/Mod64/WebMulti.cp | проверен | 9 / 5 / 77 | 5 | 154s |  |
| Ole/Mod/Client.cp | проверен | 5 / 2 / 8 | 139 | 149s | GUI |
| Ole/Mod/Data.cp | проверен | 0 / 0 / 0 | 64 | 92s | GUI |
| Ole/Mod/Server.cp | проверен | 0 / 0 / 0 | 120 | 95s | GUI |
| Ole/Mod/Storage.cp | проверен | 0 / 0 / 0 | 30 | 98s | GUI |
| Ole/Mod/Views.cp | проверен | 0 / 1 / 0 | 4 | 78s | GUI |
| Ole/Mod/Windows.cp | проверен | 1 / 4 / 0 | 0 | 16s | GUI |
| Paket/Mod/Controller.cp | проверен | 2 / 0 / 3 | 2 | 3s | GUI |
| Paket/Mod/Decode.cp | проверен | 2 / 0 / 1 | 2 | 13s | GUI |
| Paket/Mod/Feed.cp | проверен | 4 / 0 / 2 | 0 | 1s |  |
| Paket/Mod/Files.cp | проверен | 6 / 1 / 3 | 3 | 11s | GUI |
| Paket/Mod/Http.cp | проверен | 117 / 7 / 4 | 7 | 41s | GUI |
| Paket/Mod/Model.cp | проверен | 9 / 5 / 2 | 1 | 1s |  |
| Paket/Mod/Reader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Paket/Mod/View.cp | проверен | 6 / 1 / 1 | 3 | 45s | GUI |
| Raft/ModActive/Core.cp | проверен | 165 / 51 / 920 | 25 | 154s |  |
| Raft/ModActive/KvStorage.cp | проверен | 75 / 23 / 212 | 2 | 179s |  |
| Raft/ModActive/Sm.cp | проверен | 32 / 14 / 4 | 5 | 1s |  |
| Raft/ModActive/Storage.cp | проверен | 63 / 11 / 7 | 0 | 4s |  |
| Raft/ModActive/VLog.cp | проверен | 124 / 35 / 42 | 7 | 113s |  |
| Raft/ModActive/VMembers.cp | проверен | 87 / 26 / 308 | 20 | 172s |  |
| Raft/ModActive/VNode.cp | проверен | 200 / 35 / 164 | 31 | 153s |  |
| Raft/ModActive/VNodeTcp.cp | проверен | 180 / 29 / 66 | 40 | 95s |  |
| Raft/ModActive/VStore.cp | проверен | 532 / 20 / 49 | 0 | 104s |  |
| Raft_dev/Mod/Bench.cp | проверен | 19 / 5 / 7 | 7 | 77s |  |
| Raft_dev/Mod/Sim.cp | проверен | 189 / 27 / 152 | 117 | 153s |  |
| Raft_dev/Mod/VMembers.cp | проверен | 41 / 2 / 184 | 7 | 153s |  |
| Raft_dev/Mod/VNet.cp | проверен | 16 / 12 / 1 | 12 | 22s |  |
| Raft_dev/Mod/VNode.cp | проверен | 469 / 15 / 5 | 24 | 123s |  |
| Raft_dev/Mod/VNodeTcp.cp | проверен | 70 / 21 / 12 | 105 | 126s |  |
| Raft_dev/Mod/VPort.cp | проверен | 384 / 14 / 11 | 22 | 131s |  |
| Raft_dev/Mod/VSim.cp | проверен | 618 / 24 / 25 | 41 | 541s |  |
| Robust/Mod64Active/Parallel.cp | проверен | 6 / 3 / 2 | 0 | 1s |  |
| Robust_dev/Mod64/Client.cp | проверен | 36 / 4 / 6 | 0 | 4s |  |
| Robust_dev/Mod64/Parallel.cp | проверен | 10 / 0 / 10 | 0 | 2s |  |
| Sql/Mod/Browser.cp | проверен | 1 / 1 / 0 | 4 | 1s | GUI |
| Sql/Mod/Controls.cp | проверен | 178 / 18 / 184 | 165 | 153s | GUI |
| Sql/Mod/DB.cp | проверен | 101 / 35 / 41 | 119 | 154s |  |
| Sql/Mod/Drivers.cp | проверен | 32 / 4 / 5 | 0 | 24s |  |
| Sql/Mod/ObxDB.cp | проверен | 42 / 10 / 19 | 0 | 5s |  |
| Sql/Mod/ObxExt.cp | проверен | 1 / 4 / 12 | 0 | 1s |  |
| Sql/Mod/ObxGen.cp | проверен | 54 / 9 / 20 | 0 | 68s | GUI |
| Sql/Mod/ObxInit.cp | проверен | 42 / 0 / 0 | 0 | 1s |  |
| Sql/Mod/ObxNets.cp | проверен | 72 / 5 / 16 | 0 | 38s |  |
| Sql/Mod/ObxTab.cp | проверен | 15 / 0 / 3 | 2 | 4s | GUI |
| Sql/Mod/ObxUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Sql/Mod/ObxViews.cp | проверен | 124 / 20 / 30 | 28 | 154s | GUI |
| Std/Mod/Api.cp | проверен | 34 / 5 / 101 | 6 | 153s | GUI |
| Std/Mod/CFrames.cp | проверен | 19 / 8 / 0 | 0 | 2s | GUI |
| Std/Mod/Clocks.cp | проверен | 63 / 3 / 41 | 2 | 50s | GUI |
| Std/Mod/Cmds.cp | проверен | 81 / 7 / 147 | 61 | 154s | GUI |
| Std/Mod/Coder.cp | проверен | 14 / 3 / 14 | 37 | 154s | GUI |
| Std/Mod/ColorDialog.cp | проверен | 45 / 19 / 0 | 25 | 53s | GUI |
| Std/Mod/Config.cp | проверен | 3 / 0 / 3 | 2 | 8s | GUI |
| Std/Mod/Debug.cp | проверен | 18 / 3 / 11 | 17 | 62s | GUI |
| Std/Mod/Dialog.cp | проверен | 116 / 25 / 45 | 8 | 153s | GUI |
| Std/Mod/Documents.cp | проверен | 114 / 19 / 1034 | 220 | 154s | GUI |
| Std/Mod/FilesBrowser.cp | проверен | 195 / 15 / 67 | 142 | 154s | GUI |
| Std/Mod/Folds.cp | проверен | 11 / 6 / 17 | 88 | 117s | GUI |
| Std/Mod/Grids.cp | проверен | 24 / 16 / 389 | 272 | 153s | GUI |
| Std/Mod/Headers.cp | проверен | 229 / 12 / 12 | 23 | 154s | GUI |
| Std/Mod/Inflate.cp | проверен | 252 / 14 / 14 | 15 | 12s |  |
| Std/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Std/Mod/Links.cp | проверен | 105 / 22 / 67 | 124 | 154s | GUI |
| Std/Mod/Loader.cp | проверен | 47 / 5 / 18 | 12 | 48s |  |
| Std/Mod/Log.cp | проверен | 2 / 2 / 22 | 28 | 42s | GUI |
| Std/Mod/MenuTool.cp | проверен | 7 / 2 / 7 | 9 | 39s | GUI |
| Std/Mod/Menus.cp | проверен | 40 / 16 / 16 | 173 | 136s | GUI |
| Std/Mod/Pictures.cp | проверен | 295 / 8 / 2 | 5 | 25s | GUI |
| Std/Mod/Rasters.cp | проверен | 194 / 35 / 14 | 17 | 153s | GUI |
| Std/Mod/RastersPng.cp | проверен | 94 / 15 / 12 | 5 | 92s | GUI |
| Std/Mod/Registry.cp | проверен | 8 / 0 / 0 | 0 | 0s |  |
| Std/Mod/Scrollbars.cp | проверен | 231 / 65 / 127 | 48 | 162s | GUI |
| Std/Mod/Scrollers.cp | проверен | 316 / 29 / 296 | 91 | 153s | GUI |
| Std/Mod/Stamps.cp | проверен | 17 / 7 / 33 | 65 | 154s | GUI |
| Std/Mod/StdCFrames.cp | проверен | 24 / 1 / 547 | 34056 | 154s | GUI |
| Std/Mod/TabFrames.cp | проверен | 332 / 60 / 82 | 57 | 153s | GUI |
| Std/Mod/TabViews.cp | проверен | 136 / 15 / 5 | 81 | 123s | GUI |
| Std/Mod/Tables.cp | проверен | 164 / 22 / 177 | 92 | 153s | GUI |
| Std/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 11 | 5s | GUI |
| Std/Mod/Tiles.cp | проверен | 2 / 1 / 3 | 130 | 110s | GUI |
| Std/Mod/ViewSizer.cp | проверен | 0 / 4 / 2 | 7 | 3s | GUI |
| Std/Mod/Windows.cp | проверен | 24 / 4 / 262 | 369 | 154s | GUI |
| Std/Mod64/Loader.cp | проверен | 47 / 5 / 18 | 12 | 20s |  |
| System/Mod/Console.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| System/Mod/Containers.cp | проверен | 284 / 4 / 6 | 107 | 112s | GUI |
| System/Mod/Controllers.cp | проверен | 39 / 1 / 17 | 61 | 96s | GUI |
| System/Mod/Controls.cp | проверен | 56 / 7 / 146 | 104213 | 153s | GUI |
| System/Mod/Converters.cp | проверен | 18 / 1 / 4 | 1 | 14s |  |
| System/Mod/Dates.cp | проверен | 42 / 26 / 1 | 0 | 23s |  |
| System/Mod/Dialog.cp | проверен | 63 / 19 / 21 | 133 | 112s | GUI |
| System/Mod/Documents.cp | проверен | 107 / 20 / 1172 | 132 | 154s | GUI |
| System/Mod/Files.cp | проверен | 3 / 0 / 0 | 0 | 0s |  |
| System/Mod/Files64.cp | проверен | 3 / 0 / 0 | 0 | 1s |  |
| System/Mod/Fonts.cp | проверен | 5 / 0 / 0 | 0 | 0s |  |
| System/Mod/In.cp | проверен | 2 / 1 / 0 | 3 | 0s | GUI |
| System/Mod/Int64.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| System/Mod/Integers.cp | проверен | 64 / 71 / 244 | 23 | 153s |  |
| System/Mod/Kernel.cp | проверен | 184 / 19 / 33 | 120 | 101s |  |
| System/Mod/Librarian.cp | проверен | 6 / 1 / 3 | 2 | 2s |  |
| System/Mod/Log.cp | проверен | 18 / 0 / 0 | 1 | 0s |  |
| System/Mod/Loop.cp | проверен | 2 / 1 / 8 | 0 | 24s |  |
| System/Mod/Math.cp | проверен | 13 / 0 / 1 | 9 | 0s |  |
| System/Mod/Mechanisms.cp | проверен | 0 / 5 / 0 | 3 | 1s | GUI |
| System/Mod/Meta.cp | проверен | 26 / 13 / 19 | 136 | 9s |  |
| System/Mod/Models.cp | проверен | 78 / 0 / 32 | 2 | 4s | GUI |
| System/Mod/Ports.cp | проверен | 150 / 94 / 33 | 1 | 4s | GUI |
| System/Mod/Printers.cp | проверен | 13 / 0 / 0 | 0 | 1s | GUI |
| System/Mod/Printing.cp | проверен | 15 / 3 / 15 | 6 | 13s | GUI |
| System/Mod/Properties.cp | проверен | 49 / 9 / 1 | 6 | 10s | GUI |
| System/Mod/SMath.cp | проверен | 13 / 0 / 1 | 7 | 0s |  |
| System/Mod/Sequencers.cp | проверен | 11 / 1 / 3 | 0 | 7s |  |
| System/Mod/Services.cp | проверен | 255 / 6 / 1679 | 142 | 153s |  |
| System/Mod/Stores.cp | проверен | 213 / 50 / 62 | 30 | 72s |  |
| System/Mod/Stores64.cp | проверен | 20 / 30 / 12 | 31 | 5s |  |
| System/Mod/Strings.cp | проверен | 316 / 43 / 334 | 5 | 153s |  |
| System/Mod/Utf.cp | проверен | 35 / 1 / 1 | 1 | 1s |  |
| System/Mod/Views.cp | проверен | 125 / 19 / 375 | 117 | 154s | GUI |
| System/Mod/Windows.cp | проверен | 326 / 35 / 30 | 258 | 154s | GUI |
| System/Mod64/Int64.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| System/Mod64/Kernel.cp | проверен | 159 / 20 / 24 | 128 | 107s |  |
| System/Mod64/Kernel64.cp | проверен | 0 / 1 / 0 | 5 | 3s |  |
| System/Mod64/Math.cp | проверен | 15 / 1 / 1 | 9 | 1s |  |
| System/Mod64/Stores64.cp | проверен | 20 / 30 / 12 | 31 | 7s |  |
| System/Mod64Active/Kernel.cp | проверен | 244 / 34 / 39 | 158 | 116s |  |
| System/Mod64Active/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Kernel.cp | проверен | 246 / 31 / 48 | 154 | 130s |  |
| System/ModActive/Os.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Poller.cp | проверен | 2 / 0 / 0 | 2 | 0s |  |
| System/ModActive/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Tasks.cp | проверен | 41 / 24 / 11 | 124 | 107s | GUI |
| System_dev/Mod/ActionTrap.cp | проверен | 3 / 3 / 6 | 0 | 1s |  |
| System_dev/Mod/Basic.cp | проверен | 29 / 1 / 0 | 0 | 2s |  |
| System_dev/Mod/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod/Clock.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/Co.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/CoTests.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/GcBench.cp | проверен | 59 / 4 / 47 | 0 | 76s |  |
| System_dev/Mod/GcMany.cp | проверен | 24 / 4 / 9 | 9 | 4s |  |
| System_dev/Mod/GcStack.cp | проверен | 4 / 0 / 3 | 1 | 0s |  |
| System_dev/Mod/GcStacks.cp | проверен | 33 / 1 / 14 | 0 | 3s |  |
| System_dev/Mod/Heap.cp | проверен | 14 / 1 / 2 | 1 | 1s |  |
| System_dev/Mod/Hooks.cp | проверен | 13 / 1 / 4 | 5 | 9s |  |
| System_dev/Mod/InHeap.cp | проверен | 71 / 11 / 13 | 0 | 6s |  |
| System_dev/Mod/Int64.cp | проверен | 0 / 2 / 0 | 5 | 0s |  |
| System_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Perf.cp | проверен | 6 / 1 / 6 | 0 | 1s |  |
| System_dev/Mod/PinCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinFree.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Pins.cp | проверен | 73 / 0 / 32 | 0 | 36s |  |
| System_dev/Mod/Pump.cp | проверен | 0 / 1 / 1 | 0 | 1s |  |
| System_dev/Mod/Regs.cp | проверен | 12 / 1 / 0 | 0 | 0s |  |
| System_dev/Mod/Support.cp | проверен | 11 / 3 / 0 | 0 | 4s |  |
| System_dev/Mod/Tasks.cp | проверен | 237 / 31 / 157 | 3 | 115s |  |
| System_dev/Mod/ThreadBench.cp | проверен | 14 / 1 / 9 | 9 | 10s |  |
| System_dev/Mod/ThreadHeap.cp | проверен | 106 / 19 / 29 | 9 | 60s |  |
| System_dev/Mod/Tomb.cp | проверен | 2 / 0 / 3 | 5 | 1s |  |
| System_dev/Mod/TombCode.cp | проверен | 1 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/TombHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Trap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/TrapStack.cp | проверен | 0 / 2 / 1 | 3 | 0s |  |
| System_dev/Mod/TryTrap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/UnloadGuard.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/UnloadGuardCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/WorkerThread.cp | проверен | 9 / 7 / 10 | 6 | 4s |  |
| System_dev/Mod64/Bench.cp | проверен | 192 / 19 / 71 | 0 | 32s |  |
| System_dev/Mod64/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod64/Clock.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod64/Co.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| System_dev/Mod64/SchedTrap.cp | проверен | 24 / 6 / 3 | 1 | 3s |  |
| System_dev/Mod64/StackDirs.cp | проверен | 93 / 5 / 33 | 3 | 78s |  |
| System_dev/Mod64/TasksObj.cp | проверен | 613 / 29 / 1061 | 90 | 154s |  |
| System_dev/Mod64/TasksSim.cp | проверен | 200 / 24 / 68 | 58 | 153s | GUI |
| System_dev/Mod64/Unload.cp | проверен | 11 / 2 / 9 | 3 | 94s | GUI |
| System_dev/Mod64/UnloadCode.cp | проверен | 11 / 2 / 0 | 0 | 0s |  |
| System_dev/Mod64Active/ThreadRegBench.cp | проверен | 11 / 0 / 2 | 0 | 3s |  |
| System_dev/Mod64Active/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod64Active/WinTasks.cp | проверен | 94 / 9 / 19 | 0 | 7s |  |
| System_dev/Mod64Active/WinThreadHeap.cp | проверен | 86 / 16 / 15 | 7 | 10s |  |
| System_dev/ModActive/Os.cp | проверен | 13 / 14 / 25 | 8 | 9s |  |
| System_dev/ModActive/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/ModWin/WinPace.cp | проверен | 0 / 0 / 8 | 6 | 103s |  |
| Text/Mod/Cmds.cp | проверен | 38 / 11 / 19 | 51 | 129s | GUI |
| Text/Mod/Controllers.cp | проверен | 56 / 33 / 231 | 105 | 153s | GUI |
| Text/Mod/Mappers.cp | проверен | 130 / 27 / 64 | 24 | 153s | GUI |
| Text/Mod/Models.cp | проверен | 182 / 50 / 7 | 79 | 105s | GUI |
| Text/Mod/Rulers.cp | проверен | 198 / 82 / 257 | 109 | 153s | GUI |
| Text/Mod/Setters.cp | проверен | 138 / 32 / 3 | 24 | 12s | GUI |
| Text/Mod/Views.cp | проверен | 78 / 23 / 78 | 112 | 153s | GUI |
| Unit/Mod/Assert.cp | проверен | 188 / 13 / 93 | 1 | 19s |  |
| Unit/Mod/Runner.cp | проверен | 82 / 33 / 28 | 10 | 135s | GUI |
| Unit_dev/Mod/BadSetup.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Cyr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Example.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Unit_dev/Mod/Main.cp | проверен | 5 / 1 / 0 | 2 | 0s | GUI |
| Unit_dev/Mod/Probe.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Web/Mod/Deflate.cp | проверен | 120 / 27 / 219 | 26 | 153s |  |
| Web/Mod/Hpack.cp | проверен | 79 / 24 / 849 | 6 | 155s |  |
| Web/Mod/Http.cp | проверен | 67 / 54 / 513 | 1 | 153s |  |
| Web/Mod/Json.cp | проверен | 75 / 32 / 249 | 1 | 170s |  |
| Web/Mod/Multipart.cp | проверен | 49 / 10 / 30 | 4 | 109s |  |
| Web/Mod/Ws.cp | проверен | 85 / 52 / 18 | 0 | 101s |  |
| Web/Mod/WsDeflate.cp | проверен | 80 / 28 / 63 | 4 | 108s |  |
| Web/ModActive/Chain.cp | проверен | 203 / 56 / 284 | 14 | 153s |  |
| Web/ModActive/Client.cp | проверен | 114 / 31 / 133 | 9 | 153s |  |
| Web/ModActive/Elm.cp | проверен | 102 / 38 / 254 | 42 | 153s |  |
| Web/ModActive/Form.cp | проверен | 247 / 94 / 61 | 179 | 114s |  |
| Web/ModActive/H2.cp | проверен | 217 / 47 / 257 | 59 | 154s |  |
| Web/ModActive/H2Client.cp | проверен | 38 / 11 / 11 | 39 | 154s |  |
| Web/ModActive/H3.cp | проверен | 170 / 34 / 38 | 54 | 169s |  |
| Web/ModActive/H3Transport.cp | проверен | 238 / 66 / 185 | 27 | 153s |  |
| Web/ModActive/Qpack.cp | проверен | 256 / 81 / 439 | 9 | 153s |  |
| Web/ModActive/Quic.cp | проверен | 71 / 5 / 8 | 111 | 97s |  |
| Web/ModActive/QuicCrypto.cp | проверен | 275 / 26 / 106 | 5 | 157s |  |
| Web/ModActive/QuicServer.cp | проверен | 36 / 6 / 3 | 6 | 6s |  |
| Web/ModActive/QuicWire.cp | проверен | 102 / 54 / 9 | 4 | 21s |  |
| Web/ModActive/Reload.cp | проверен | 14 / 0 / 9 | 3 | 65s |  |
| Web/ModActive/Reply.cp | проверен | 292 / 71 / 323 | 35 | 153s |  |
| Web/ModActive/Server.cp | проверен | 263 / 31 / 166 | 110 | 154s |  |
| Web/ModActive/Sse.cp | проверен | 80 / 22 / 200 | 0 | 162s |  |
| Web/ModActive/Static.cp | проверен | 101 / 11 / 20 | 2 | 61s |  |
| Web/ModActive/Tls.cp | проверен | 33 / 13 / 35 | 5 | 154s |  |
| Web/ModActive/Transport.cp | проверен | 126 / 33 / 28 | 3 | 51s |  |
| Web/ModActive/TransportH2.cp | проверен | 64 / 17 / 295 | 26 | 153s |  |
| Web/ModActive/Upload.cp | проверен | 54 / 10 / 26 | 0 | 9s |  |
| Web/ModActive/WsActor.cp | проверен | 110 / 37 / 35 | 0 | 51s |  |
| Web/ModActive/WsClient.cp | проверен | 52 / 12 / 19 | 10 | 148s |  |
| Web/ModActive/WsServer.cp | проверен | 232 / 28 / 80 | 3 | 130s |  |
| Web_dev/Mod/Bench.cp | проверен | 2 / 3 / 1 | 3 | 1s |  |
| Web_dev/Mod/BenchChain.cp | проверен | 13 / 7 / 2 | 1 | 2s |  |
| Web_dev/Mod/Chain.cp | проверен | 29 / 10 / 459 | 26 | 161s |  |
| Web_dev/Mod/Client.cp | проверен | 33 / 5 / 97 | 2 | 147s |  |
| Web_dev/Mod/Compress.cp | проверен | 72 / 15 / 149 | 17 | 154s |  |
| Web_dev/Mod/CompressServe.cp | проверен | 57 / 3 / 30 | 4 | 85s |  |
| Web_dev/Mod/Deflate.cp | проверен | 306 / 18 / 80 | 9 | 170s |  |
| Web_dev/Mod/DeflateData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/Early.cp | проверен | 10 / 5 / 13 | 6 | 60s |  |
| Web_dev/Mod/Elm.cp | проверен | 127 / 13 / 15 | 50 | 136s |  |
| Web_dev/Mod/Form.cp | проверен | 94 / 5 / 50 | 15 | 73s |  |
| Web_dev/Mod/H2.cp | проверен | 33 / 17 / 16 | 26 | 156s |  |
| Web_dev/Mod/H2Cli.cp | проверен | 66 / 12 / 146 | 4 | 154s |  |
| Web_dev/Mod/H2Client.cp | проверен | 96 / 22 / 250 | 14 | 154s |  |
| Web_dev/Mod/H2Compress.cp | проверен | 27 / 8 / 71 | 2 | 153s |  |
| Web_dev/Mod/H2Serve.cp | проверен | 15 / 14 / 2 | 8 | 2s |  |
| Web_dev/Mod/H2Tail.cp | проверен | 112 / 22 / 102 | 55 | 156s |  |
| Web_dev/Mod/H2Tls.cp | проверен | 39 / 10 / 190 | 4 | 154s |  |
| Web_dev/Mod/H2Up.cp | проверен | 81 / 39 / 31 | 29 | 157s |  |
| Web_dev/Mod/H3.cp | проверен | 62 / 14 / 130 | 24 | 156s |  |
| Web_dev/Mod/H3Serve.cp | проверен | 82 / 16 / 153 | 0 | 158s |  |
| Web_dev/Mod/H3Transport.cp | проверен | 78 / 34 / 143 | 40 | 153s |  |
| Web_dev/Mod/Hpack.cp | проверен | 73 / 0 / 7 | 10 | 58s |  |
| Web_dev/Mod/Http.cp | проверен | 40 / 4 / 44 | 14 | 151s |  |
| Web_dev/Mod/Json.cp | проверен | 162 / 47 / 63 | 2 | 56s |  |
| Web_dev/Mod/JsonPkg.cp | проверен | 54 / 1 / 18 | 3 | 2s |  |
| Web_dev/Mod/Multipart.cp | проверен | 63 / 18 / 37 | 17 | 153s |  |
| Web_dev/Mod/Qpack.cp | проверен | 170 / 4 / 90 | 1 | 165s |  |
| Web_dev/Mod/Quic.cp | проверен | 64 / 36 / 168 | 57 | 154s |  |
| Web_dev/Mod/QuicCrypto.cp | проверен | 156 / 10 / 11 | 6 | 70s |  |
| Web_dev/Mod/QuicData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/QuicServer.cp | проверен | 42 / 8 / 125 | 6 | 161s |  |
| Web_dev/Mod/QuicWire.cp | проверен | 5 / 2 / 10 | 1 | 2s |  |
| Web_dev/Mod/Reload.cp | проверен | 15 / 4 / 58 | 32 | 154s |  |
| Web_dev/Mod/ReloadApp.cp | проверен | 11 / 3 / 2 | 0 | 1s |  |
| Web_dev/Mod/ReloadAppB.cp | проверен | 11 / 3 / 2 | 0 | 1s |  |
| Web_dev/Mod/ReloadBox.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadChain.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadHalf.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadMulti.cp | проверен | 20 / 2 / 0 | 0 | 2s |  |
| Web_dev/Mod/ReloadMultiB.cp | проверен | 20 / 2 / 0 | 0 | 2s |  |
| Web_dev/Mod/ReloadNoClose.cp | проверен | 0 / 1 / 1 | 0 | 1s |  |
| Web_dev/Mod/ReloadRb.cp | проверен | 10 / 3 / 1 | 0 | 1s |  |
| Web_dev/Mod/ReloadRbB.cp | проверен | 10 / 3 / 1 | 0 | 2s |  |
| Web_dev/Mod/ReloadSrc.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadWsl.cp | проверен | 0 / 1 / 1 | 0 | 1s |  |
| Web_dev/Mod/Reply.cp | проверен | 43 / 6 / 29 | 9 | 155s |  |
| Web_dev/Mod/Server.cp | проверен | 52 / 23 / 39 | 31 | 156s |  |
| Web_dev/Mod/Sse.cp | проверен | 19 / 8 / 64 | 6 | 161s |  |
| Web_dev/Mod/Transport.cp | проверен | 44 / 0 / 16 | 2 | 67s |  |
| Web_dev/Mod/TransportH2.cp | проверен | 24 / 14 / 24 | 44 | 156s |  |
| Web_dev/Mod/Upload.cp | проверен | 43 / 27 / 143 | 22 | 154s |  |
| Web_dev/Mod/Ws.cp | проверен | 14 / 0 / 4 | 0 | 1s |  |
| Web_dev/Mod/WsActor.cp | проверен | 138 / 9 / 48 | 21 | 154s |  |
| Web_dev/Mod/WsClient.cp | проверен | 24 / 5 / 148 | 4 | 154s |  |
| Web_dev/Mod/WsDeflate.cp | проверен | 99 / 18 / 381 | 27 | 153s |  |
| Web_dev/Mod/WsDeflateCli.cp | проверен | 2 / 0 / 39 | 2 | 59s |  |
| Web_dev/Mod/WsEcho.cp | проверен | 0 / 4 / 0 | 3 | 0s |  |
| Web_dev/Mod/WsServer.cp | проверен | 12 / 14 / 47 | 13 | 156s |  |
| Web_dev/Mod/WsTls.cp | проверен | 19 / 8 / 162 | 3 | 153s |  |
| Web_dev/Mod/WtServe.cp | проверен | 96 / 23 / 140 | 0 | 111s |  |
| Web_dev/Mod64/Scale.cp | проверен | 32 / 5 / 23 | 4 | 113s |  |
| Win/Mod/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Backends.cp | проверен | 6 / 0 / 0 | 31 | 109s | GUI |
| Win/Mod/Bitmaps.cp | проверен | 8 / 3 / 0 | 29 | 102s | GUI |
| Win/Mod/CFrames.cp | проверен | 5 / 6 / 14 | 216 | 156s | GUI |
| Win/Mod/Clipboard.cp | проверен | 0 / 4 / 0 | 3 | 81s | GUI |
| Win/Mod/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 15s | GUI |
| Win/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 5s |  |
| Win/Mod/Console.cp | проверен | 0 / 0 / 0 | 5 | 21s |  |
| Win/Mod/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Dates.cp | проверен | 0 / 0 / 2 | 2 | 34s |  |
| Win/Mod/Dialog.cp | проверен | 5 / 3 / 1 | 34 | 139s | GUI |
| Win/Mod/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Env.cp | проверен | 11 / 5 / 2 | 2 | 22s |  |
| Win/Mod/Files.cp | проверен | 26 / 5 / 7 | 63 | 103s |  |
| Win/Mod/Files64.cp | проверен | 13 / 2 / 4 | 59 | 98s |  |
| Win/Mod/Fonts.cp | проверен | 30 / 6 / 22 | 26 | 140s | GUI |
| Win/Mod/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gui.cp | проверен | 0 / 0 / 0 | 2 | 26s |  |
| Win/Mod/Init.cp | проверен | 0 / 0 / 0 | 5 | 95s | GUI |
| Win/Mod/IntDialog.cp | проверен | 0 / 0 / 0 | 9 | 132s |  |
| Win/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Win/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/Kernel.cp | проверен | 1 / 1 / 1 | 28 | 140s |  |
| Win/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Mechanisms.cp | проверен | 3 / 12 / 40 | 26 | 154s | GUI |
| Win/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/PackedFiles.cp | проверен | 25 / 3 / 5 | 48 | 99s |  |
| Win/Mod/Pictures.cp | проверен | 5 / 5 / 1 | 29 | 122s | GUI |
| Win/Mod/Ports.cp | проверен | 30 / 0 / 4 | 37 | 118s | GUI |
| Win/Mod/Printers.cp | проверен | 6 / 2 / 2 | 16 | 108s | GUI |
| Win/Mod/Rasters.cp | проверен | 28 / 5 / 5 | 4 | 63s | GUI |
| Win/Mod/Registry.cp | проверен | 0 / 0 / 0 | 12 | 68s |  |
| Win/Mod/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 29s | GUI |
| Win/Mod/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/SqlOdbc.cp | проверен | 1 / 0 / 0 | 24 | 93s |  |
| Win/Mod/SqlOdbc3.cp | проверен | 5 / 0 / 0 | 23 | 58s |  |
| Win/Mod/TabFrames.cp | проверен | 6 / 3 / 9 | 24 | 134s | GUI |
| Win/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 13 | 154s | GUI |
| Win/Mod/Windows.cp | проверен | 5 / 4 / 1 | 90 | 132s | GUI |
| Win/Mod64/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Backends.cp | проверен | 6 / 0 / 0 | 31 | 103s | GUI |
| Win/Mod64/Bitmaps.cp | проверен | 23 / 3 / 4 | 28 | 116s | GUI |
| Win/Mod64/CFrames.cp | проверен | 6 / 6 / 14 | 216 | 155s | GUI |
| Win/Mod64/Clipboard.cp | проверен | 0 / 0 / 0 | 27 | 92s | GUI |
| Win/Mod64/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 15s | GUI |
| Win/Mod64/Config.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Win/Mod64/Console.cp | проверен | 0 / 0 / 0 | 5 | 16s |  |
| Win/Mod64/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Dates.cp | проверен | 0 / 0 / 2 | 2 | 31s |  |
| Win/Mod64/Dialog.cp | проверен | 2 / 0 / 0 | 22 | 95s | GUI |
| Win/Mod64/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Env.cp | проверен | 14 / 5 / 2 | 1 | 37s |  |
| Win/Mod64/Files.cp | проверен | 31 / 6 / 10 | 42 | 113s |  |
| Win/Mod64/Files64.cp | проверен | 18 / 5 / 6 | 45 | 109s |  |
| Win/Mod64/Fonts.cp | проверен | 23 / 0 / 19 | 27 | 127s | GUI |
| Win/Mod64/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gui.cp | проверен | 0 / 0 / 0 | 1 | 14s |  |
| Win/Mod64/Init.cp | проверен | 0 / 0 / 0 | 5 | 92s | GUI |
| Win/Mod64/Kernel.cp | проверен | 0 / 0 / 2 | 48 | 95s |  |
| Win/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 5s |  |
| Win/Mod64/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Mechanisms.cp | проверен | 1 / 2 / 1 | 56 | 105s | GUI |
| Win/Mod64/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ntdll.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Pace.cp | проверен | 1 / 1 / 0 | 3 | 32s |  |
| Win/Mod64/PackedFiles.cp | проверен | 25 / 3 / 5 | 48 | 99s |  |
| Win/Mod64/Pictures.cp | проверен | 16 / 6 / 16 | 25 | 161s | GUI |
| Win/Mod64/Ports.cp | проверен | 32 / 0 / 4 | 35 | 112s | GUI |
| Win/Mod64/Printers.cp | проверен | 6 / 2 / 2 | 16 | 103s | GUI |
| Win/Mod64/Rasters.cp | проверен | 28 / 5 / 5 | 4 | 49s | GUI |
| Win/Mod64/Registry.cp | проверен | 0 / 0 / 0 | 12 | 79s |  |
| Win/Mod64/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 12s | GUI |
| Win/Mod64/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/SqlOdbc.cp | проверен | 5 / 0 / 0 | 23 | 88s |  |
| Win/Mod64/SqlOdbc3.cp | проверен | 5 / 0 / 0 | 23 | 64s |  |
| Win/Mod64/TabFrames.cp | проверен | 6 / 3 / 9 | 24 | 133s | GUI |
| Win/Mod64/TextConv.cp | проверен | 9 / 3 / 0 | 13 | 98s | GUI |
| Win/Mod64/Trace.cp | проверен | 9 / 0 / 2 | 2 | 56s |  |
| Win/Mod64/Windows.cp | проверен | 5 / 4 / 1 | 90 | 136s | GUI |
| Win/Mod64Active/AsyncWork.cp | проверен | 22 / 4 / 7 | 10 | 99s |  |
| Win/Mod64Active/BCrypt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Console.cp | проверен | 19 / 10 / 0 | 10 | 120s |  |
| Win/Mod64Active/Kernel.cp | проверен | 0 / 0 / 2 | 58 | 94s |  |
| Win/Mod64Active/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Os.cp | проверен | 21 / 4 / 15 | 41 | 137s |  |
| Win/Mod64Active/Sock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Xhtml/Mod/EntitySets.cp | проверен | 1 / 6 / 0 | 0 | 0s |  |
| Xhtml/Mod/Exporter.cp | проверен | 43 / 31 / 10 | 13 | 46s | GUI |
| Xhtml/Mod/StdFileWriters.cp | проверен | 59 / 14 / 95 | 6 | 152s |  |
| Xhtml/Mod/TextTableMarkers.cp | проверен | 58 / 1 / 11 | 0 | 2s | GUI |
| Xhtml/Mod/Writers.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
