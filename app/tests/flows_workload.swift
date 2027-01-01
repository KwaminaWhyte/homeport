// More of flows.swift: what making a game may take of this Mac, from the player's setting to the tools and compilers that run.
import AppKit

extension Flows {
    /// `packed` holds SkiFree loose, and in one/game.7z; `tools` is a stand-in for 7z that takes 700 MB to open it: see run.sh.
    @MainActor static func workload(_ library: Library, _ maker: Maker, packed: URL, tools: URL, _ check: Check) async {
        let store = library.store, skifree = library.games.first { $0.id == "skifree" }!, gigabyte: UInt64 = 1 << 30
        let mac = { Workload(store, physical: 16 * gigabyte, cores: 10) }
        let keys = [Workload.memoryKey, Workload.jobsKey]
        let given = { () -> [String: String] in Maker.environment(library.workload, own: [:]).filter { [Workload.memoryName, Workload.jobsName].contains($0.key) } }

        [Workload.memoryName, Workload.jobsName].forEach { unsetenv($0) } // of whoever runs the tests
        let first = library.workload
        check("a tool usually gets a quarter of the memory, and two cores stay free", first.memory == first.usualMemory && mac().memory == 4096 && Workload(store, physical: 8 * gigabyte, cores: 8).memory == 4096
              && Workload(store, physical: 24 * gigabyte, cores: 8).memory == 6144 && first.jobs == max(1, ProcessInfo.processInfo.processorCount - 2) && mac().jobs == 8 && mac().mostMemory == 16384)
        check("nothing is handed on that the player did not set", given().isEmpty && keys.allSatisfy { store.object(forKey: $0) == nil })
        check("there is always one core, and never more than 64 GB", Workload(store, physical: 8 * gigabyte, cores: 1).jobs == 1 && Workload(store, physical: 8 * gigabyte, cores: 2).jobs == 1
              && Workload(store, physical: 512 * gigabyte, cores: 32).mostMemory == 65536)
        check("the window offers what this Mac has", Workload(store, physical: 18 * gigabyte, cores: 11).memories == [512, 1024, 2048, 3072, 4096, 6144, 8192, 12288, 16384, 18432]
              && Workload(store, physical: 128 * gigabyte, cores: 11).memories.last == 65536 && [512, 2048, 2500].map(Workload.words) == ["512 MB", "2 GB", "2.4 GB"])

        library.workload.memory = 3072
        library.workload.jobs = 1
        check("both are kept", Library(store).workload.memory == 3072 && Library(store).workload.jobs == 1 && store.persistentDomain(forName: UserDefaults.standard.string(forKey: "store")!)?[Workload.memoryKey] as? Int == 3072)
        check("and handed on", given() == [Workload.memoryName: "3072", Workload.jobsName: "1"])
        check("the same variables, set for Homeport itself, go first", Maker.environment(library.workload, own: ["HOMEPORT_JOBS": "3", "HOMEPORT_PEEL_MEMORY": "", "HOMEPORT_PEEL_TOOLS": "", "PATH": "/x"])
              .filter { $0.key.hasPrefix("HOMEPORT_") } == ["HOMEPORT_JOBS": "3", "HOMEPORT_PEEL_MEMORY": "3072", "HOMEPORT_PEEL_TOOLS": "", "HOMEPORT_PROCESS_GROUP": "1"])

        var asked = mac()
        asked.memory = 1 << 40; asked.jobs = .max
        check("no more than there is", asked.memory == 16384 && asked.jobs == 10)
        asked.memory = -1; asked.jobs = 0
        check("and no less than what works", asked.memory == 512 && asked.jobs == 1)
        for (wrong, memory, jobs) in [("lots", 4096, 8), (Data([1, 2]), 4096, 8), (Double.nan, 4096, 8), (Double.infinity, 4096, 8), (-5, 512, 1), (0, 512, 1), (Int.min, 512, 1), (Int.max, 16384, 10), (1e300, 4096, 8)] as [(Any, Int, Int)] {
            keys.forEach { store.set(wrong, forKey: $0) }
            check("preferences that say \(wrong) are bounded", mac().memory == memory && mac().jobs == jobs)
        }

        // The two sides agree about what a number means.
        func python() -> [String] {
            let program = Process(), said = Pipe()
            program.executableURL = library.parts.appendingPathComponent("python/bin/python3")
            program.arguments = ["-IBc", "import sys; sys.path.insert(0, sys.argv[1]); import peel, build_code; print(peel.Limits().memory >> 20, build_code.cores(), peel.most_memory() >> 20)", library.parts.path]
            program.environment = Maker.environment(library.workload, own: [:])
            program.standardOutput = said
            try! program.run()
            let text = String(decoding: said.fileHandleForReading.readDataToEndOfFile(), as: UTF8.self)
            program.waitUntilExit()
            return text.split(whereSeparator: \.isWhitespace).map(String.init)
        }
        for (memory, jobs) in [(2048, first.usualJobs), (512, 1), (3000, 2), (.max, .max)] {
            library.workload.memory = memory
            library.workload.jobs = jobs
            let now = library.workload
            check("Python reads \(now.memory) MB and \(now.jobs) at once as the window means them", python() == [now.memory, now.jobs, now.mostMemory].map(String.init))
        }

        // The whole way: the button, make_game.py, and the tools and compilers that it runs.
        setenv("HOMEPORT_PEEL_TOOLS", tools.path, 1)
        library.workload.memory = 512
        let stopped = await maker.make(from: packed.appendingPathComponent("one"), game: skifree)
        check("a tool that takes more is stopped, and Homeport names the setting", stopped == nil && maker.trouble?.text.contains("more than 512 MB of memory") == true
              && maker.trouble?.detail.contains("\"Memory for unpacking\"") == true)
        maker.trouble = nil
        library.workload.memory = 1024
        library.workload.jobs = 1
        let (one, most) = await compilers(library) { await maker.make(from: packed.appendingPathComponent("one"), game: skifree) }
        check("with more memory the same package is opened and the game made", one == "skifree" && maker.trouble == nil)
        check("one compiler at a time, as was set", most == 1)
        unsetenv("HOMEPORT_PEEL_TOOLS")
        library.workload.jobs = library.workload.cores
        let (all, many) = await compilers(library) { await maker.make(from: packed.appendingPathComponent("loose/ski32.exe"), game: skifree) }
        check("and more when more were set (\(many) were seen)", all == "skifree" && many > 1 && many <= library.workload.cores)

        library.workload.memory = library.workload.usualMemory
        library.workload.jobs = library.workload.usualJobs
        check("back to the usual leaves nothing behind", keys.allSatisfy { store.object(forKey: $0) == nil } && given().isEmpty && library.workload == first)
    }

    /// The most compilers of this app that were seen beside each other while `work` ran. SkiFree is three files, and two of them take a
    /// moment only, so the system is asked directly and often.
    @MainActor private static func compilers<Made>(_ library: Library, _ work: @MainActor () async -> Made) async -> (Made, Int) {
        let compiler = library.parts.appendingPathComponent("compiler/bin/clang").path // the system has it with /private before it
        let look = Task.detached { () -> Int in
            var most = 0, path = [CChar](repeating: 0, count: 4096), all = [pid_t](repeating: 0, count: 20000)
            while !Task.isCancelled {
                let found = Int(proc_listallpids(&all, Int32(all.count * MemoryLayout<pid_t>.size)))
                most = max(most, all.prefix(max(found, 0)).filter { pid in
                    pid > 0 && proc_pidpath(pid, &path, UInt32(path.count)) > 0 && String(cString: path).hasSuffix(compiler)
                }.count)
                usleep(1000)
            }
            return most
        }
        let made = await work()
        look.cancel()
        return (made, await look.value)
    }
}
