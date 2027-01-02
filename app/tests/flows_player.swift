// More of flows.swift: what players have around their games.
import AppKit

extension Flows {
    @MainActor static func player(_ library: Library, _ check: Check) async {
        let skifree = library.games.first { $0.id == "skifree" }!
        await copies(library, skifree, check)
        await playtime(library, skifree, check)
        newerSettings(library, check)
        await lastTime(library, skifree, check)
        await renewal(library, skifree, check)
        await shortcuts(library, skifree, check)
    }

    /// Copies of saves in a folder that the player picked, and everything that can be wrong with one. Nothing here is a real iCloud Drive.
    @MainActor static func copies(_ library: Library, _ game: Game, _ check: Check) async {
        let disk = FileManager.default, support = library.support.appendingPathComponent("copies"), picked = support.appendingPathComponent("picked")
        let saves = Saves(game.id, app: library.apps[game.id], support: support), there = Copies(game: game.id, saves: saves, picked: picked)
        let at = { (path: String) in saves.place.appendingPathComponent(path) }
        let write = { (path: String, text: String) in try! disk.createDirectory(at: at(path).deletingLastPathComponent(), withIntermediateDirectories: true); try! Data(text.utf8).write(to: at(path)) }
        let read = { (path: String) in try? String(contentsOf: at(path), encoding: .utf8) }
        func trouble(_ what: () throws -> Void) -> Copies.Trouble? {
            do { try what() } catch { return error as? Copies.Trouble ?? .other("\(error)") }
            return nil
        }
        func names() -> [String] { ((try? disk.contentsOfDirectory(atPath: there.place.path)) ?? []).sorted() }

        try! disk.createDirectory(at: saves.place, withIntermediateDirectories: true)
        try! disk.copyItem(at: library.apps[game.id]!.appendingPathComponent("Contents/Resources/game"), to: at("game"))
        write("game/slots/one.sav", "one")
        write("registry.txt", "score")
        check("a picked folder that is gone is said, and not made anew", trouble { try there.make() } == .gone("picked") && !disk.fileExists(atPath: picked.path))
        try! disk.createDirectory(at: picked, withIntermediateDirectories: true)
        try! Data("mine".utf8).write(to: picked.appendingPathComponent("holiday.txt"))
        let first = try? there.make()
        check("saves are copied to a picked folder", first?.files.map(\.path) == ["game/slots/one.sav", "registry.txt"] && there.all().whole.map(\.files) == [first?.files] && there.all().broken == 0)
        check("nothing new makes no second copy", (try? there.make()) == .some(nil) && names().count == 1)
        write("registry.txt", "score 2")
        check("a change makes one", (try? there.make())??.files.count == 2 && there.all().whole.count == 2)

        // Going back
        write("game/slots/two.sav", "two")
        check("a copy is put back, and what was there is kept first", trouble { try there.restore(first!) } == nil && read("registry.txt") == "score" && read("game/slots/two.sav") == nil && saves.backups().first?.files == 3)
        let new = Copies(game: game.id, saves: Saves(game.id, app: library.apps[game.id], support: support.appendingPathComponent("other mac")), picked: picked)
        check("also on another Mac, where the game was never played", trouble { try new.restore(new.all().whole.last!) } == nil && new.saves.files().count == 2)
        check("and a game without its app says so", { do { try Copies(game: game.id, saves: Saves(game.id, app: nil, support: support.appendingPathComponent("no app")), picked: picked).restore(first!); return false } catch { return error is Saves.Trouble } }())

        // Copies that are not whole, as a folder that is taken to other Macs can have them
        let before = saves.files(), kept = saves.backups().count
        func spoilt(_ name: String, _ change: (URL) -> Void) -> Copies.Copy {
            let folder = there.place.appendingPathComponent(name)
            try! disk.copyItem(at: first!.folder, to: folder)
            change(folder)
            return Copies.Copy(folder: folder, date: first!.date, files: first!.files)
        }
        let lacking = spoilt("lacking") { try! disk.removeItem(at: $0.appendingPathComponent("files/game/slots/one.sav")) }
        let short = spoilt("short") { try! Data("sc".utf8).write(to: $0.appendingPathComponent("files/registry.txt")) }
        let changed = spoilt("changed") { try! Data("SCORE".utf8).write(to: $0.appendingPathComponent("files/registry.txt")) }
        let unlisted = spoilt("unlisted") { try! disk.removeItem(at: $0.appendingPathComponent("homeport-copy.json")) }
        let closed = spoilt("closed") { try! disk.setAttributes([.posixPermissions: 0], ofItemAtPath: $0.appendingPathComponent("files/registry.txt").path) }
        check("a copy that lacks a file is refused", trouble { try there.restore(lacking) } == .lacking("game/slots/one.sav"))
        check("so is one with a file cut short", trouble { try there.restore(short) } == .damaged("registry.txt"))
        check("and one with other contents of the same size", trouble { try there.restore(changed) } == .damaged("registry.txt"))
        check("and one with a file that cannot be fetched", trouble { try there.restore(closed) } == .lacking("registry.txt"))
        check("the present saves are not touched by any of these", saves.files() == before && saves.backups().count == kept
              && !((try? disk.contentsOfDirectory(atPath: saves.kept.path)) ?? []).contains { $0.hasPrefix(".fetched") })
        check("what is not whole is never offered", !there.all().whole.contains { [lacking, short, unlisted].map(\.folder.lastPathComponent).contains($0.folder.lastPathComponent) } && there.all().broken == 3)
        try! disk.setAttributes([.posixPermissions: 0o644], ofItemAtPath: closed.folder.appendingPathComponent("files/registry.txt").path)
        try! disk.removeItem(at: closed.folder)
        try! disk.removeItem(at: changed.folder)
        check("a list cannot name a file outside the game's folder", !Copies.inside("../other/save.dat") && !Copies.inside("/etc/hosts") && !Copies.inside("game//x") && Copies.inside("game/a..b.sav"))

        // The limit
        for n in 0..<(Copies.most + 2) {
            write("registry.txt", "round \(n)")
            if n == 0 { try! Data("a note".utf8).write(to: first!.folder.appendingPathComponent("files/my note.txt")) } // the oldest of all, with something in it that is not ours
            _ = try! there.make()
        }
        let whole = there.all().whole
        check("the last ones are kept, and one with somebody's own file in it", whole.count == Copies.most + 1 && whole.last?.folder.lastPathComponent == first!.folder.lastPathComponent
              && disk.fileExists(atPath: first!.folder.appendingPathComponent("files/my note.txt").path) && whole.dropLast().allSatisfy { $0.date > first!.date })
        check("nothing else is ever taken away", ["lacking", "short", "unlisted"].allSatisfy(names().contains) && (try? String(contentsOf: picked.appendingPathComponent("holiday.txt"), encoding: .utf8)) == "mine")

        // Folders that take nothing
        write("registry.txt", "later")
        try! disk.setAttributes([.posixPermissions: 0o555], ofItemAtPath: there.place.path)
        check("a folder that may not be written is said", trouble { try there.make() } == .readOnly("picked") && there.all().whole.count == whole.count)
        try! disk.setAttributes([.posixPermissions: 0o755], ofItemAtPath: there.place.path)
        fullDisk(support, saves, check)

        // The switch, with a store of its own
        let own = UserDefaults.standard.string(forKey: "store")! + ".copies" // a path in the work folder
        let store = UserDefaults(suiteName: own)!
        let keeper = Keeper(library, store)
        check("nothing is copied until a folder is picked", keeper.folder == nil && !keeper.after && keeper.copies(game.id) == nil)
        let gone = support.appendingPathComponent("unplugged")
        keeper.use(gone)
        try? disk.createDirectory(at: library.support.appendingPathComponent(game.id), withIntermediateDirectories: true)
        try! Data("x".utf8).write(to: library.support.appendingPathComponent("\(game.id)/registry.txt"))
        await keeper.copy([game.id]).value
        check("a copy that failed says why until the next one is made", keeper.troubles[game.id]?.contains("“unplugged” is not there") == true && Keeper(library, store).folder == gone)
        try! disk.createDirectory(at: gone, withIntermediateDirectories: true)
        keeper.played([game.id])
        await keeper.copy([]).value
        check("without the switch nothing is copied after a play", keeper.made == 0)
        keeper.after = true
        await keeper.copy([]).value
        check("with it the game is copied", keeper.made >= 1 && keeper.troubles.isEmpty && keeper.copies(game.id)!.all().whole.count == 1)
        let made = keeper.made
        keeper.played([game.id])
        await keeper.copy([]).value
        check("and not again when nothing was saved", keeper.made == made)
        try? disk.removeItem(at: support)
    }

    private static func hdiutil(_ arguments: String...) -> Bool {
        let tool = Process()
        tool.executableURL = URL(fileURLWithPath: "/usr/bin/hdiutil")
        tool.arguments = arguments
        tool.standardOutput = FileHandle.nullDevice
        tool.standardError = FileHandle.nullDevice
        guard (try? tool.run()) != nil else { return false }
        tool.waitUntilExit()
        return tool.terminationStatus == 0
    }
    /// A small disk image, so that it is really full. It never shows on the desktop.
    private static func smallDisk(_ base: URL, _ megabytes: Int) -> URL? {
        let image = base.appendingPathComponent("small.dmg"), mount = base.appendingPathComponent("small disk")
        try! FileManager.default.createDirectory(at: mount, withIntermediateDirectories: true)
        guard hdiutil("create", "-size", "\(megabytes)m", "-fs", "HFS+", "-volname", "Small", image.path),
              hdiutil("attach", image.path, "-nobrowse", "-noautoopen", "-mountpoint", mount.path) else { print("skipped a full disk: no disk image here"); return nil }
        return mount
    }
    @MainActor private static func fullDisk(_ base: URL, _ saves: Saves, _ check: Check) {
        guard let mount = smallDisk(base, 4) else { return }
        let disk = FileManager.default
        let there = Copies(game: "small", saves: saves, picked: mount), large = saves.place.appendingPathComponent("game/large.sav")
        let good = try? there.make()
        try! Data(repeating: 7, count: 8 << 20).write(to: large)
        var said: Copies.Trouble?
        do { try there.make() } catch { said = error as? Copies.Trouble }
        let left = (try? disk.contentsOfDirectory(atPath: there.place.path)) ?? []
        check("a full disk is said, leaves nothing half made, and takes no older copy", said == .full("small disk") && good != nil && left == [good?.folder.lastPathComponent] && there.all().whole.count == 1)
        try! disk.removeItem(at: large)
        _ = hdiutil("detach", mount.path)
    }
}

extension Flows {
    /// The spans that games write themselves: kit/src/window/played.c, tests/kit/person.c.
    @MainActor static func playtime(_ library: Library, _ game: Game, _ check: Check) async {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = TimeZone(identifier: "UTC")!
        calendar.firstWeekday = 2
        let monday = calendar.date(from: DateComponents(year: 2026, month: 12, day: 28))!, day = 86400.0
        func line(_ from: TimeInterval, _ to: TimeInterval) -> String { String(format: "%010d %010d\n", Int(monday.timeIntervalSince1970 + from), Int(monday.timeIntervalSince1970 + to)) }
        let now = monday.addingTimeInterval(2 * day)
        let time = Playtime(line(-9 * day, -9 * day + 7200) + line(-600, 600) + line(3600, 3600) + line(7200, 9000), now: now)
        check("hours are added up, a play over midnight is parted between the weeks", time.total == 7200 + 1200 + 1800 && time.week(now, calendar) == 600 + 1800 && time.last == monday.addingTimeInterval(9000))
        let two = Playtime(line(0, 1000) + line(10, 500) + line(900, 1500), now: now)
        check("two programs of one game at a time count once", two.total == 1500 && two.spans.count == 1)
        check("sessions, the longest one, and the days a play falls on", time.sessions == 3 && time.longest.map { $0.to.timeIntervalSince($0.from) } == 7200
              && time.days(calendar) == Set([monday.addingTimeInterval(-9 * day), monday.addingTimeInterval(-day), monday])
              && Playtime.days([time, two], calendar) == time.days(calendar))
        let threeDays = Set([monday, monday.addingTimeInterval(day), monday.addingTimeInterval(2 * day)])
        check("days in a row count back from today or yesterday and stop at a gap",
              Playtime.streak(threeDays, now: monday.addingTimeInterval(2 * day + 3600), calendar) == 3
              && Playtime.streak(threeDays, now: monday.addingTimeInterval(day + 3600), calendar) == 2
              && Playtime.streak(threeDays, now: monday.addingTimeInterval(3 * day + 3600), calendar) == 3
              && Playtime.streak(threeDays, now: monday.addingTimeInterval(4 * day + 3600), calendar) == 0
              && Playtime.streak(Set([monday, monday.addingTimeInterval(2 * day)]), now: monday.addingTimeInterval(2 * day + 60), calendar) == 1)
        check("a line that was cut or makes no sense is no time", Playtime(line(0, 60) + "0000000000 0000009999\n17000\nx y\n" + line(500, 400) + line(400 * day, 401 * day) + "17669", now: now).total == 60)
        check("it is said in plain words", Playtime.words(30) == "less than a minute" && Playtime.words(60) == "1 minute" && Playtime.words(7500) == "2 hours, 5 minutes" && Playtime.words(3600) == "1 hour" && Playtime.words(123 * 3600 + 59) == "123 hours" && Playtime.words(7500, short: true) == "2 h 5 min")
        let times = Times(library), file = Playtime.file(game.id, library.support)
        check("a game never played has none", times.all[game.id] == nil && times.total(game.id) == 0)
        try! FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try! line(-day, -day + 600).write(to: file, atomically: true, encoding: .utf8)
        await times.look()
        check("it is read from the game's own folder, and is not one of its saves", times.total(game.id) == 600 && !Saves(game.id, app: library.apps[game.id], support: library.support).files().contains { $0.path.hasPrefix("kit-") })
        check("a game that is made now counts", library.counting.contains(game.id))
        let diary = Diary(library.own.appendingPathComponent("playtime test"))
        check("the last played game comes first, also one that was started without Homeport", times.recent(library, diary).map(\.id) == [game.id] && times.last(game.id, diary) == times.all[game.id]?.last)
        diary.play(game.id)
        check("what Homeport saw counts too", times.last(game.id, diary)! > times.all[game.id]!.last!)
        try? FileManager.default.removeItem(at: file)
    }
}

extension Flows {
    /// The lines that kit/src/window/settings.c reads: tests/kit/settings.c.
    @MainActor static func newerSettings(_ library: Library, _ check: Check) {
        check("the display stays on and no frame rate is shown, unless the player says so", GameSettings("volume\t50\n").awake && GameSettings("volume\t50\n").rate == .off)
        var mine = GameSettings()
        (mine.awake, mine.rate) = (false, .number)
        try! mine.write("player", library.support)
        let read = GameSettings.read("player", library.support)
        check("both are kept, in the game's words", !read.awake && read.rate == .number && mine.text.contains("\nawake\t0\nrate\t1\n"))
        mine.rate = .panel
        check("the panel is kept too, and a word that nobody knows shows nothing", GameSettings(mine.text) == mine && mine.text.contains("\nrate\t2\n") && mine.reset.rate == .off && ["", "3", "-1", "yes"].allSatisfy { GameSettings("rate\t\($0)\n").rate == .off })

        check("a limit of pictures a second is off at first, and then no line says so", GameSettings("").limit == nil && !GameSettings("").text.contains("limit"))
        check("a limit is a whole number from 10 to 1000", GameSettings("limit\t30\n").limit == 30 && GameSettings("limit\t30\nlimit\t40\n").limit == 40 && ["0", "5", "9", "1001", "fast", "30.5", ""].allSatisfy { GameSettings("limit\t30\nlimit\t\($0)\n").limit == nil })
        mine.limit = 48
        check("it is kept, in the game's words", GameSettings(mine.text) == mine && mine.text.contains("\nlimit\t48\n") && mine.reset.limit == nil)
        check("a game is as sharp as the display at first, and only the other choice has a line", GameSettings("").sharp && !GameSettings("").text.contains("sharp"))
        mine.sharp = false
        check("that is kept, in the game's words", GameSettings(mine.text) == mine && mine.text.contains("\nsharp\t0\n") && mine.reset.sharp)
        check("offered is what comes out exactly on the display", FrameLimit.offered(120) == [60, 40, 30, 24] && FrameLimit.offered(60) == [30] && FrameLimit.offered(59) == [30] && FrameLimit.offered(144) == [72, 48, 36, 24] && FrameLimit.offered(30).isEmpty
              && FrameLimit.offered(0) == [30] && [60, 75, 100, 120, 144, 165, 240].allSatisfy { rate in FrameLimit.offered(rate).allSatisfy { FrameLimit.shown($0, rate) == $0 && rate % $0 == 0 } })
        check("a number between is told as what it will be", FrameLimit.shown(50, 120) == 40 && FrameLimit.shown(40, 60) == 30 && FrameLimit.shown(40, 120) == 40 && FrameLimit.shown(200, 60) == 60 && FrameLimit.shown(10, 60) == 10)

        let place = GameSettings.file("player", library.support), foreign = ["# by hand", "later\t1\tx", "", "alone", "key\tW", "later\t2"]
        try! "\(foreign[0])\nvolume\t40\n\(foreign[1...3].joined(separator: "\n"))\nkey\tA\tLeft\n\(foreign[4...].joined(separator: "\n"))".write(to: place, atomically: true, encoding: .utf8)
        var changed = GameSettings.read("player", library.support)
        changed.smooth = true
        for _ in 0..<2 { try! changed.write("player", library.support); changed = GameSettings.read("player", library.support) }
        let lines = try! String(contentsOf: place, encoding: .utf8).components(separatedBy: "\n")
        check("lines that Homeport does not know stay as they are, in their order", changed.others == foreign && Array(lines.suffix(7)) == foreign + [""] && lines.contains("volume\t40") && lines.contains("smooth\t1") && lines.contains("key\tA\tLeft") && lines.count == 13)
        check("also when all settings are put back", changed.reset.others == foreign && changed.reset.volume == 100 && changed.reset != changed && GameSettings().text == GameSettings(GameSettings().text).text)
    }

    /// What games write about their last run: kit/src/window/last_time.c, tests/kit/person.c.
    @MainActor static func lastTime(_ library: Library, _ game: Game, _ check: Check) async {
        let support = library.support, file = LastTime.file(game.id, support), disk = FileManager.default
        try! disk.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        let gone = Process() // its number is nobody's now
        gone.executableURL = URL(fileURLWithPath: "/usr/bin/true")
        try! gone.run()
        gone.waitUntilExit()
        func ended(_ told: String, after seconds: Double = 600, by process: pid_t? = nil, began: Date = Date().addingTimeInterval(-600)) -> String? {
            try! "== \(process ?? gone.processIdentifier) \(Int(began.timeIntervalSince1970))\n\(told)".write(to: file, atomically: true, encoding: .utf8)
            try! disk.setAttributes([.modificationDate: began.addingTimeInterval(seconds)], ofItemAtPath: file.path)
            return LastTime.read(game.id, support)?.words
        }
        try? disk.removeItem(at: file)
        check("a game that ended well has nothing to say", LastTime.read(game.id, support) == nil)
        check("a missing part of Windows is named", ended("converted program stopped: it called NoSuchCall in KERNEL32 from 0x401000, which the bridge does not have yet\n") == "It asked Windows for something that Homeport does not have yet (NoSuchCall).")
        check("so is code that was not converted", ended("converted program stopped: it reached code at 0x401000 that was not converted (return address 0x402000)\n")?.contains("had not converted") == true)
        check("and a stop of another kind", ended("message \"A\": b\nconverted program stopped: too many DLLs\n") == "It stopped: too many DLLs.")
        check("the game's own message comes first", ended("message \"Sorry\": No joystick.\nPlug one in.\nconverted program ended with exit code 6\n") == "It showed the message “Sorry: No joystick. Plug one in.” and closed.")
        check("then its last words", ended("converted program wrote this, where nobody reads it:\npanic: no picture\nconverted program ended with exit code 2\n") == "It closed by itself. Its last words were “panic: no picture”.")
        check("an end with a number alone is a fault only at the start", ended("converted program ended with exit code 1\n") == nil && ended("converted program ended with exit code 1\n", after: 5)?.contains("soon after its start") == true)
        check("the memory guard is told", ended("skifree: ended, because it uses 15000 MB of this Mac's memory\n")?.contains("memory") == true)
        check("one that left no word crashed or was forced", ended("") == "It closed without a word. It crashed, or was forced to quit.")
        check("a very long message is cut", ended("message \"Long\": \(String(repeating: "word ", count: 700))\nconverted program ended with exit code 1\n").map { $0.count < 300 } == true)
        check("one that still runs has not ended", ended("", by: getpid()) == nil)
        check("nor is it news when the Mac was started again since", ended("", began: LastTime.boot.addingTimeInterval(-60)) == nil)
        try! "nonsense".write(to: file, atomically: true, encoding: .utf8)
        check("a file that makes no sense says nothing", LastTime.read(game.id, support) == nil)

        let ends = Ends(library)
        _ = ended("")
        await ends.look()
        check("the page knows it", ends.all[game.id] != nil)
        ends.forget(game.id)
        await ends.look()
        check("closed, it does not come back", ends.all[game.id] == nil && !disk.fileExists(atPath: file.path))
        _ = ended("")
        ends.force(game.id)
        await ends.look()
        check("a game that the player ended from Homeport is no news", ends.all[game.id] == nil && !disk.fileExists(atPath: file.path))
        _ = ended("")
        await ends.look()
        check("the next time it is", ends.all[game.id] != nil)
        ends.forget(game.id)
    }
}

extension Flows {
    /// A game that an earlier Homeport made is converted again: tests/python/test_replacing.py has the steps of the change itself.
    @MainActor static func renewal(_ library: Library, _ game: Game, _ check: Check) async {
        let ours = "2026-12-29 0123456789abcdef"
        check("an app without a mark was made earlier, one with other parts by an older or a newer Homeport", Age(nil, ours: ours) == .unmarked && Age(ours, ours: ours) == .current
              && Age("2026-12-01 fedcba9876543210", ours: ours) == .older && Age("2027-01-01 fedcba9876543210", ours: ours) == .newer && Age("2027-01-01 0123456789abcdef", ours: ours) == .current && Age(nil, ours: nil) == .current)
        check("a game made now has the mark of this Homeport", library.marks[game.id] != nil && library.marks[game.id] == library.ours && library.age(game) == .current)

        let disk = FileManager.default, own = library.own.appendingPathComponent("renewal"), ski = own.appendingPathComponent("My copy")
        let maker = Maker(library), works = Works(library, maker, Diary(own.appendingPathComponent("diary"))), saves = { Saves(game.id, app: library.apps[game.id], support: library.support) }
        works.isOpen = { _ in false }
        func app() -> URL { library.apps[game.id]! }
        func add(_ what: [String: Any], _ app: URL) { // to its Info.plist. An older Homeport is made up that way
            let file = app.appendingPathComponent("Contents/Info.plist"), info = NSMutableDictionary(contentsOf: file)!
            for (key, value) in what { info[key] = value is NSNull ? nil : value }
            try! info.write(to: file)
            library.refresh()
        }
        func all(_ place: URL) -> [String: String] {
            Dictionary(uniqueKeysWithValues: (disk.enumerator(atPath: place.path)?.compactMap { $0 as? String } ?? []).compactMap { path in (try? Maker.digest(of: place.appendingPathComponent(path))).map { (path, $0) } })
        }
        func run(_ copy: URL?, _ game: Game) async -> Job {
            let job = works.add(copy, game: game)!
            while works.current != nil { try? await Task.sleep(for: .milliseconds(50)) }
            return works.diary.jobs.first { $0.id == job.id }!
        }
        try? disk.removeItem(at: own)
        try! disk.createDirectory(at: ski, withIntermediateDirectories: true)
        try! disk.copyItem(at: URL(fileURLWithPath: UserDefaults.standard.string(forKey: "ski")!), to: ski.appendingPathComponent("ski32.exe"))
        let place = library.support.appendingPathComponent(game.id)
        if !disk.fileExists(atPath: place.appendingPathComponent("game").path) { try! disk.copyItem(at: app().appendingPathComponent("Contents/Resources/game"), to: place.appendingPathComponent("game")) }
        for (path, text) in [("game/save.dat", "far"), ("registry.txt", "score"), ("kit-settings.txt", "volume\t7\n")] { try! text.write(to: place.appendingPathComponent(path), atomically: true, encoding: .utf8) }
        add(["HomeportSettings": 2], app())
        let without = !library.limiting.contains(game.id)
        add(["HomeportSettings": 3], app())
        check("a limit is offered only for a game that holds it", without && library.limiting.contains(game.id) && library.counting.contains(game.id))
        let dull = !library.sharpening.contains(game.id)
        add(["HomeportSettings": 5], app())
        check("full sharpness is offered only for a game that knows it", dull && library.sharpening.contains(game.id) && library.limiting.contains(game.id))
        let plain = !library.measuring.contains(game.id)
        add(["HomeportSettings": 6], app())
        check("the panel is offered only for a game that has it", plain && library.measuring.contains(game.id) && library.sharpening.contains(game.id))
        add(["HomeportParts": NSNull(), "HomeportSettings": 1, "MadeByTest": true], app())
        check("so an older app is known", library.age(game) == .unmarked && library.age(game).again && !library.counting.contains(game.id))
        let kept = place.appendingPathComponent("not converted"), late = UserDefaults.standard.string(forKey: "late").map { URL(fileURLWithPath: $0) }, sha = late.map { try! Maker.digest(of: $0) } ?? String(repeating: "a", count: 64)
        check("a game that asked for nothing more says nothing", Missing.names(game.id, library.support).isEmpty)
        try! disk.createDirectory(at: kept, withIntermediateDirectories: true)
        if let late { try! disk.copyItem(at: late, to: kept.appendingPathComponent("\(sha).dll")) }
        try! "\(sha) \(place.path)/game/late.dll\n".write(to: kept.appendingPathComponent("list.txt"), atomically: true, encoding: .utf8)
        try! "part\t\(place.path)/game/bin/level.exe\npart\t/somewhere/else.exe\nhelper\t\(place.path)/game/bin/level.exe\n".write(to: kept.appendingPathComponent("programs.txt"), atomically: true, encoding: .utf8)
        check("what it asked for while it was played is told by name, once", Missing.names(game.id, library.support) == ["late.dll", "level.exe"])
        let old = all(app()), files = all(place)
        func untouched() -> Bool { all(app()) == old && all(place) == files }

        // One after the other, what can go wrong
        works.isOpen = { _ in true }
        var job = await run(ski, game)
        check("an open game is left alone", job.state == .failed && maker.trouble?.text == "SkiFree is open." && maker.trouble?.detail.contains(Works.kept) == true && untouched())
        works.isOpen = { _ in false }
        setenv("HOMEPORT_TOOL_CODESIGN", "/usr/bin/false", 1)
        job = await run(ski, game)
        unsetenv("HOMEPORT_TOOL_CODESIGN")
        check("a failure in the middle leaves the old app and its files as they were", job.state == .failed && maker.trouble?.detail.contains(Works.kept) == true && untouched())
        check("the saves were backed up before", saves().backups().first?.note == "Before converting again" && saves().backups().first?.files == saves().files().count)
        check("without a known copy it is downloaded or asked for", works.source(game) == .download && works.source(library.games.first { $0.id == "zztest" }!) == .gone(nil))
        if let net = library.games.first(where: { $0.id == "zznet" }) {
            let fake = library.folder.appendingPathComponent("\(net.title).app")
            if !disk.fileExists(atPath: fake.path) { try! disk.copyItem(at: app(), to: fake) }
            add(["MadeFromGame": net.id], fake)
            let before = all(fake)
            job = await run(URL(fileURLWithPath: UserDefaults.standard.string(forKey: "doubt")!).appendingPathComponent("net"), net)
            check("a game that can no longer be made says so before anything is built, and stays", job.state == .failed && maker.trouble?.text.contains("cannot be made now") == true && maker.trouble?.detail.contains(".NET") == true && maker.trouble?.detail.contains(Works.kept) == true
                  && !job.detail.contains("Converter report") && all(fake) == before)
            try! disk.removeItem(at: fake)
            library.refresh()
        }
        let size = (disk.enumerator(at: app(), includingPropertiesForKeys: [.fileSizeKey])!.compactMap { try? ($0 as! URL).resourceValues(forKeys: [.fileSizeKey]).fileSize }.reduce(0, +)) >> 20
        if let mount = smallDisk(own, size * 3 / 2 + 10) {
            let usual = library.folder, others = library.apps.filter { $0.key != game.id }.map(\.value), aside = own.appendingPathComponent("aside")
            try! disk.createDirectory(at: aside, withIntermediateDirectories: true)
            for other in others { try! disk.moveItem(at: other, to: aside.appendingPathComponent(other.lastPathComponent)) } // there is no room for them
            library.refresh()
            check("the app moves to a small disk", library.use(mount).isEmpty)
            job = await run(ski, game)
            check("a full disk leaves the old app and its files as they were", job.state == .failed && maker.trouble?.text == "The disk is full." && untouched() && (try! disk.contentsOfDirectory(atPath: mount.path)).filter { $0.contains("making") }.isEmpty)
            _ = library.use(usual)
            for other in others { try! disk.moveItem(at: aside.appendingPathComponent(other.lastPathComponent), to: other) }
            library.refresh()
            _ = hdiutil("detach", mount.path)
            library.store.removeObject(forKey: "folder")
        }

        job = await run(ski, game)
        let info = NSDictionary(contentsOf: app().appendingPathComponent("Contents/Info.plist"))
        check("converted again it is made with this Homeport's parts", job.state == .done && library.age(game) == .current && library.counting.contains(game.id) && info?["MadeByTest"] == nil)
        let now = all(place)
        check("its saves and settings stayed", ["game/save.dat", "registry.txt", "kit-settings.txt"].allSatisfy { now[$0] == files[$0] && now[$0] != nil } && !now.keys.contains { $0.hasPrefix("game-") })
        if late != nil {
            func code() -> Bool { try! Data(contentsOf: app().appendingPathComponent("Contents/Frameworks/libgame.dylib")).range(of: Data(sha.utf8)) != nil }
            check("the DLL that turned up while playing is in the new app", code())
        }
        check("what turned up while playing is offered no more, and is no save", Missing.names(game.id, library.support).isEmpty && !saves().files().contains { $0.path.contains("converted") })
        check("what it was made from is remembered", works.source(game) == .copy(ski) && Diary(own.appendingPathComponent("diary")).places[game.id] == ski)
        works.clear()
        check("also when the list of what was done is cleared", works.source(game) == .copy(ski))
        try! disk.moveItem(at: ski, to: own.appendingPathComponent("Elsewhere"))
        check("a folder that is gone is asked for", works.source(game) == .gone(ski))
        try? disk.removeItem(at: own)
    }

    /// A game that comes with terms waits for the player, and an answer counts for that text only.
    /// What Siri and the Shortcuts app run. Whether macOS offers it needs a person: here nothing is opened for real.
    @MainActor static func shortcuts(_ library: Library, _ game: Game, _ check: Check) async {
        var opened: [URL] = []
        let usual = Asked.open
        Asked.library = library
        Asked.open = { opened.append($0) }
        defer { Asked.open = usual; Asked.library = nil }
        let made = (try? await MadeGames().suggestedEntities()) ?? []
        check("Shortcuts offers the games that were made, and no others", Set(made.map(\.id)) == Set(library.games.map(\.id).filter { library.apps[$0] != nil }) && made.contains { $0.title == game.title })
        let named = (try? await MadeGames().entities(matching: game.title.lowercased())) ?? [], kept = (try? await MadeGames().entities(for: [game.id, "nothing"])) ?? []
        check("a game is found by its name and by a kept shortcut", named.contains { $0.id == game.id } && kept.map(\.id) == [game.id])
        let play = PlayGame()
        play.game = MadeGame(id: game.id, title: game.title)
        _ = try? await play.perform()
        check("the shortcut opens that game", opened == [library.apps[game.id]].compactMap { $0 })
        play.game = MadeGame(id: "murk", title: "Murk")
        var told = ""
        do { _ = try await play.perform() } catch { told = (error as? Asked.Gone).map { String(localized: $0.localizedStringResource) } ?? "" }
        check("a shortcut for a game that is gone says so", told == "Murk is not on this Mac any more. You can add it again in Homeport." && opened.count == 1)
    }

    @MainActor static func terms(_ library: Library, _ maker: Maker, _ ski: URL, _ check: Check) async {
        let disk = FileManager.default, copy = library.support.appendingPathComponent("with terms")
        try! disk.createDirectory(at: copy, withIntermediateDirectories: true)
        try! disk.copyItem(at: ski, to: copy.appendingPathComponent("ski32.exe"))
        try! "End User Licence Agreement\n\nBy playing this game you agree to all of these terms, and that you do not sell it.\n".write(to: copy.appendingPathComponent("EULA.txt"), atomically: true, encoding: .utf8)
        func make(_ answer: Bool) async -> (asked: Maker.Terms?, made: String?) {
            let job = Task { await maker.make(from: copy, game: nil) }
            for _ in 0..<300 where maker.terms == nil { try? await Task.sleep(for: .milliseconds(20)) }
            let asked = maker.terms
            if asked != nil { maker.answer(answer) }
            return (asked, await job.value)
        }
        let no = await make(false)
        check("the terms are shown before a game is made", no.asked?.name == "EULA.txt" && no.asked?.text.hasPrefix("End User Licence Agreement") == true)
        check("who does not agree gets no game and no error", no.made == nil && maker.trouble == nil && maker.unknown == nil && maker.terms == nil)
        let yes = await make(true)
        check("who agrees gets it", yes.asked == no.asked && yes.made == "skifree")
        let job = Task { await maker.make(from: copy, game: nil) }
        var again = false
        while maker.working == nil { try? await Task.sleep(for: .milliseconds(5)) }
        while maker.working != nil { again = again || maker.terms != nil; try? await Task.sleep(for: .milliseconds(20)) }
        check("the same terms are asked about once", await job.value == "skifree" && !again)
        try! disk.removeItem(at: copy)
    }
}
