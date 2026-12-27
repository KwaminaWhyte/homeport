// Runs what the window's buttons run, without the window. Built into a copy of the app by app/tests/run.sh.
import AppKit

@main struct Flows {
    @MainActor static func main() async {
        setbuf(stdout, nil) // what was checked is seen even if a check crashes
        let library = Library(), maker = Maker(library), arguments = CommandLine.arguments
        var failed = 0
        func check(_ what: String, _ good: Bool) {
            print("\(good ? "ok     " : "FAILED ") \(what)")
            if !good { failed += 1 }
        }
        func value(_ name: String) -> URL { URL(fileURLWithPath: UserDefaults.standard.string(forKey: name) ?? "/nowhere") }
        let game = { (id: String) in library.games.first { $0.id == id }! }
        check("the list is read", library.games.count >= 3 && library.apps.isEmpty)

        check("a dropped .exe is recognised", await maker.make(from: value("ski"), game: nil) == "skifree" && library.apps["skifree"] != nil)
        check("it has a picture and an icon", library.picture(game("skifree")) != nil && library.icon(game("skifree")) != nil)
        check("making it again replaces it", await maker.make(from: value("ski"), game: game("skifree")) == "skifree" && maker.trouble == nil)

        _ = await maker.make(from: value("ski"), game: game("murk"))
        check("another game's copy is refused", maker.trouble?.game == "murk" && maker.trouble?.text == "This is not Murk.")
        _ = await maker.make(from: URL(fileURLWithPath: "/nowhere/x.zip"), game: game("murk"))
        check("a file that is gone is refused", maker.trouble?.text == "That file is no longer there.")

        if arguments.contains("-other") {
            _ = await maker.make(from: value("other"), game: nil)
            check("a game not on the list says what it needs", maker.unknown?.programs.first?.found.isEmpty == false && maker.trouble == nil)
        }
        let stopping = Task { await maker.make(from: value("ski"), game: game("skifree")) }
        try? await Task.sleep(for: .milliseconds(700))
        maker.stop()
        check("stopping makes nothing and is no error", await stopping.value == nil && maker.trouble == nil && maker.working == nil)
        check("the app made before is still there", library.apps["skifree"] != nil)

        await checks(library, maker, value("ski"), check)
        await queue(library, maker, value("ski"), check)
        saves(library, game("skifree"), check)
        settings(library, check)
        if arguments.contains("-download") {
            check("a download is made into an app", await maker.downloadAndMake(game("cavestory")) == "cavestory" && library.apps["cavestory"] != nil)
        }
        exit(failed == 0 ? 0 : 1)
    }

    typealias Check = (String, Bool) -> Void

    @MainActor static func checks(_ library: Library, _ maker: Maker, _ ski: URL, _ check: Check) async {
        let known = await maker.check(ski)
        check("checking a listed game says so", known?.verdict == "listed" && known?.game == "skifree" && known?.programs.first?.machine == "32-bit x86")
        let odd = library.support.appendingPathComponent("odd.rar")
        try? FileManager.default.createDirectory(at: library.support, withIntermediateDirectories: true)
        try? Data("Rar!\u{1a}\u{07}\u{01}".utf8).write(to: odd)
        let packed = await maker.check(odd)
        check("an archive is told apart", packed?.verdict == "unpack" && packed?.text.contains("RAR") == true)
        _ = await maker.make(from: odd, game: nil)
        check("dropping one explains it too", maker.unknown?.verdict == "unpack" && maker.trouble == nil)
        maker.unknown = nil
    }

    @MainActor static func queue(_ library: Library, _ maker: Maker, _ ski: URL, _ check: Check) async {
        let works = Works(library, maker, Diary(library.own)), skifree = library.games.first { $0.id == "skifree" }!, murk = library.games.first { $0.id == "murk" }!
        var made: [String] = []
        works.made = { made.append($0) }
        works.add(ski, game: skifree)
        works.add(ski, game: murk)
        let third = works.add(ski, game: nil)!
        check("a game waits for its turn, once", works.waiting.count == 2 && works.add(ski, game: murk) == nil && works.has("murk"))
        works.stop(third)
        while works.current != nil { try? await Task.sleep(for: .milliseconds(50)) }
        let states = works.diary.jobs.map(\.state)
        check("each in the queue ends as it should", states == [.stopped, .failed, .done] && made == ["skifree"])
        check("a failed one can be tried again", works.canRepeat(works.diary.jobs[1]) && !works.canRepeat(works.diary.jobs[2]))
        let again = Diary(library.own)
        check("what was done is remembered", again.jobs.map(\.state) == states && again.jobs[1].text == "This is not Murk." && again.jobs[2].seconds > 0)
        works.clear()
        check("and can be cleared", Diary(library.own).jobs.isEmpty)
    }

    /// With a game folder like the one that a game makes when it first starts.
    @MainActor static func saves(_ library: Library, _ game: Game, _ check: Check) {
        let disk = FileManager.default, app = library.apps[game.id]!, saves = Saves(game.id, app: app, support: library.support), place = saves.place
        let read = { (path: String) in try? String(contentsOf: place.appendingPathComponent(path), encoding: .utf8) }
        let write = { (path: String, text: String) in try! Data(text.utf8).write(to: place.appendingPathComponent(path)) }
        check("a game never played has no saves", saves.files().isEmpty && (try? saves.backUp()) == .some(nil))
        try! disk.createDirectory(at: place, withIntermediateDirectories: true)
        try! disk.copyItem(at: app.appendingPathComponent("Contents/Resources/game"), to: place.appendingPathComponent("game"))
        // SkiFree reads no files of its own, so a file is put in the app and in the copy it runs from.
        for folder in [saves.original!, place.appendingPathComponent("game")] {
            let level = folder.appendingPathComponent("level.dat")
            try! Data("level".utf8).write(to: level)
            try! disk.setAttributes([.modificationDate: Date(timeIntervalSince1970: 1e9)], ofItemAtPath: level.path)
        }
        check("nor has one that wrote nothing", saves.files().isEmpty)
        let own = saves.original!, first = try! disk.contentsOfDirectory(atPath: own.path).sorted()[0], before = try! Data(contentsOf: own.appendingPathComponent(first))
        write("game/save.dat", "one")
        write("game/\(first)", "changed")
        write("registry.txt", "score")
        write("kit-settings.txt", "volume\t5")
        check("new and changed files are its saves", Set(saves.files().map(\.path)) == ["game/save.dat", "game/\(first)", "registry.txt"])
        let backup = try! saves.backUp("mine")!
        check("they can be backed up", saves.backups().count == 1 && backup.files == 3 && saves.backups()[0].note == "mine")
        write("game/save.dat", "two")
        write("game/extra.dat", "later")
        try! saves.restore(backup)
        check("and put back", read("game/save.dat") == "one" && read("game/extra.dat") == nil && read("registry.txt") == "score" && read("kit-settings.txt") == "volume\t5")
        check("what was there is kept first", saves.backups().count == 2 && saves.backups()[0].files == 4)
        try! saves.startAgain()
        check("starting again leaves the game as new", saves.files().isEmpty && (try? Data(contentsOf: place.appendingPathComponent("game/\(first)"))) == before && saves.backups().count == 3)
        try! disk.removeItem(at: place)
        try! saves.restore(backup)
        check("saves come back to a game not played yet, whole", read("game/save.dat") == "one" && (try! disk.contentsOfDirectory(atPath: own.path)).allSatisfy { disk.fileExists(atPath: place.appendingPathComponent("game/\($0)").path) })
    }

    @MainActor static func settings(_ library: Library, _ check: Check) {
        var mine = GameSettings()
        check("settings are the usual ones at first", GameSettings.read("other", library.support) == mine && library.modern.contains("skifree"))
        mine.full = true; mine.volume = 30; mine.pads = GameSettings.controller
        mine.keys = [.init(from: "W", to: "Up"), .init(from: "=", to: "Space"), .init(from: "", to: "")]
        try! mine.write("other", library.support)
        let read = GameSettings.read("other", library.support)
        check("they are kept", read.full && !read.smooth && read.volume == 30 && read.keys.map(\.from) == ["W", "="] && read.pads.count == GameSettings.controller.count)
        let elsewhere = library.folder.deletingLastPathComponent().appendingPathComponent("elsewhere")
        try! FileManager.default.createDirectory(at: elsewhere, withIntermediateDirectories: true)
        let old = library.folder
        check("the games move to another folder", library.use(elsewhere).isEmpty && library.apps["skifree"]?.path.contains("elsewhere") == true && library.use(old).isEmpty)
        UserDefaults.standard.removeObject(forKey: "folder")
    }
}
