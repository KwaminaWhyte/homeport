// Runs what the window's buttons run, without the window. Built into a copy of the app by app/tests/run.sh.
import AppKit

@main struct Flows {
    @MainActor static func main() async {
        setbuf(stdout, nil) // what was checked is seen even if a check crashes
        // Preferences in a file of the test's own: the service that keeps them asks neither HOME nor CFFIXED_USER_HOME where the player's are.
        let store = UserDefaults(suiteName: UserDefaults.standard.string(forKey: "store")!)!
        let library = Library(store), maker = Maker(library), arguments = CommandLine.arguments
        var failed = 0
        func check(_ what: String, _ good: Bool) {
            print("\(good ? "ok     " : "FAILED ") \(what)")
            if !good { failed += 1 }
        }
        func value(_ name: String) -> URL { URL(fileURLWithPath: UserDefaults.standard.string(forKey: name) ?? "/nowhere") }
        let game = { (id: String) in library.games.first { $0.id == id }! }
        check("the list is read", library.games.count >= 3 && library.apps.isEmpty)
        check("broken recipes are visible, not dropped", library.problems.count == 1 && library.problems.first?.contains("zzbroken") == true)
        check("the test recipe is on the list", library.games.contains { $0.id == "zztest" })

        check("a dropped .exe is recognised", await maker.make(from: value("ski"), game: nil) == "skifree" && library.apps["skifree"] != nil)
        check("converter diagnostics are kept", maker.diagnostics.contains("Converter report:"))
        check("downloads keep the URL's archive extension", Maker.downloadName(URL(string: "https://example.com/a.7z")!, id: "g") == "g.7z"
              && Maker.downloadName(URL(string: "https://example.com/a.tar.gz")!, id: "g") == "g.tar.gz"
              && Maker.downloadName(URL(string: "https://example.com/a.exe")!, id: "g") == "a.exe"
              && Maker.downloadName(URL(string: "https://example.com/api/zip/abc")!, id: "g") == "g.zip")
        check("the digest helper matches the recipe sha", (try? Maker.digest(of: value("ski"))) == "3572d3757638bc1ae388c3d007ba59ba1f370911901e2a35d2f1297e8cf0ff35")
        try? FileManager.default.createDirectory(at: library.support, withIntermediateDirectories: true)
        let fakeDownload = library.support.appendingPathComponent("wrong-download.zip")
        try? Data("not the game".utf8).write(to: fakeDownload)
        let actualDigest = (try? Maker.digest(of: fakeDownload)) ?? ""
        var accepted = false
        do { try Maker.verify(fakeDownload, expected: actualDigest, site: "Example"); accepted = !actualDigest.isEmpty } catch {}
        check("the digest helper accepts the right sha", accepted)
        let wrongDigest = String(repeating: "a", count: 64)
        var refused = false
        do { try Maker.verify(fakeDownload, expected: wrongDigest, site: "Example") } catch let error as Maker.DownloadProblem {
            refused = error.errorDescription?.contains(actualDigest) == true && error.errorDescription?.contains(wrongDigest) == true
                && error.errorDescription?.contains("Example") == true
        } catch {}
        check("the digest helper refuses a wrong sha", refused)
        let fakeDownloadGame = Game(id: "zzdownload", title: "Fake Download", maker: "Test", year: 2000, about: "x", known: "", tint: nil,
                                    program: Game.Program(version: "1"),
                                    download: Game.Download(url: URL(string: "https://example.invalid/game.zip")!, size: "", site: "Example", sha256: wrongDigest),
                                    keys: [])
        maker.fetcher = { _, to in try FileManager.default.copyItem(at: fakeDownload, to: to) }
        let wrongMade = await maker.downloadAndMake(fakeDownloadGame)
        maker.fetcher = nil
        check("a download with a wrong sha is refused before building", wrongMade == nil && maker.trouble?.text == "The download was not the right file."
              && maker.trouble?.detail.contains(wrongDigest) == true && maker.trouble?.detail.contains("Example") == true && library.apps["zzdownload"] == nil)
        try? FileManager.default.removeItem(at: fakeDownload)
        check("it has a picture and an icon", library.picture(game("skifree")) != nil && library.icon(game("skifree")) != nil)
        check("making it again replaces it", await maker.make(from: value("ski"), game: game("skifree")) == "skifree" && maker.trouble == nil)

        _ = await maker.make(from: value("ski"), game: game("murk"))
        check("another game's copy is refused", maker.trouble?.game == "murk" && maker.trouble?.text == "This is not Murk.")
        _ = await maker.make(from: URL(fileURLWithPath: "/nowhere/x.zip"), game: game("murk"))
        check("a file that is gone is refused", maker.trouble?.text == "That file is no longer there.")

        if arguments.contains("-other") {
            check("a game without a recipe is made", await maker.make(from: value("other"), game: nil)?.hasPrefix("win-") == true && maker.trouble == nil)
        }
        let stopping = Task { await maker.make(from: value("ski"), game: game("skifree")) }
        try? await Task.sleep(for: .milliseconds(700))
        maker.stop()
        check("stopping makes nothing and is no error", await stopping.value == nil && maker.trouble == nil && maker.working == nil)
        check("the app made before is still there", library.apps["skifree"] != nil)

        await checks(library, maker, value("ski"), check)
        await queue(library, maker, value("ski"), check)
        await doubts(library, maker, value("doubt"), check)
        await anyGame(library, maker, value("ski"), check)
        await staleRefresh(library, maker, value("ski"), game("zztest"), check)
        await deletedAppRefresh(library, maker, value("ski"), game("zztest"), check)
        await repackUnknown(library, maker, check)
        await repackMade(library, maker, value("ski"), check)
        await terms(library, maker, value("ski"), check)
        await foreignApp(library, maker, value("ski"), game("zztest"), check)
        if arguments.contains("-wide") { await wide(library, maker, value("wide"), game("zzwide"), check) }
        saves(library, game("skifree"), check)
        placesElsewhere(library, game("skifree"), check)
        await player(library, check)
        freezes(library, check)
        rating(game("skifree"), check)
        await mac(library, maker, value("ski"), check)
        settings(library, check)
        await workload(library, maker, packed: value("packed"), tools: value("standins"), check)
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
        check("Homeport offers to unpack it", packed?.opens == true && packed?.advice.first?.hasPrefix("Homeport can try to unpack it") == true)
        check("an archive is told apart", packed?.verdict == "unpack" && packed?.text.contains("RAR") == true)
        check("an archive names its free tool and steps", packed?.tools?.contains("unar/lsar") == true && packed?.layers?.isEmpty == false && packed?.steps?.isEmpty == false)
        _ = await maker.make(from: odd, game: nil)
        check("dropping one explains it too", maker.unknown?.verdict == "unpack" && maker.trouble == nil)
        check("what was tried is not offered again", maker.unknown?.opens != true && maker.unknown?.advice.first?.hasPrefix("Homeport can try") == false)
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

    /// What the check knows cannot run is said before anything is built. Only where a try may help is one offered.
    @MainActor static func doubts(_ library: Library, _ maker: Maker, _ folder: URL, _ check: Check) async {
        let works = Works(library, maker, Diary(library.own))
        func made(_ job: Job?) async -> Job? {
            while works.current != nil { try? await Task.sleep(for: .milliseconds(50)) }
            return works.diary.jobs.first { $0.id == job?.id }
        }
        let net = await made(works.add(folder.appendingPathComponent("net"), game: nil))
        check("a .NET program is refused in plain words", net?.state == .failed && net?.text == "It is a .NET program." && net?.detail.contains("not made of machine code") == true)
        check("and no try is offered", net?.doubted == nil && works.doubted("zznet") == nil)
        let vulkan = await made(works.add(folder.appendingPathComponent("vulkan"), game: nil))
        check("a missing part is said before anything is built", vulkan?.text == "Homeport cannot do Vulkan yet, and the game needs it to run." && vulkan?.doubted == true && !maker.diagnostics.contains("Converter report:"))
        let again = await made(works.doubted("zzvulkan").flatMap { works.again($0) })
        check("the player can try it all the same", again?.anyway == true && again?.doubted == nil && again?.text != vulkan?.text && maker.diagnostics.contains("Converter report:"))
        works.clear()
        maker.trouble = nil
    }

    /// A game that no recipe is for, in a .zip with a helper beside it: it is made like any other, and has its place in the library.
    @MainActor static func anyGame(_ library: Library, _ maker: Maker, _ ski: URL, _ check: Check) async {
        NSApplication.shared.setActivationPolicy(.prohibited) // Chosen asks it for the player's attention
        let disk = FileManager.default, base = library.support.appendingPathComponent("fixtures/zip"), pack = base.appendingPathComponent("In here")
        try? disk.removeItem(at: base)
        try! disk.createDirectory(at: pack, withIntermediateDirectories: true)
        var changed = try! Data(contentsOf: ski)
        changed[changed.count - 1] ^= 0xff
        for name in ["Snow_Fun.exe", "unins000.exe"] { try! changed.write(to: pack.appendingPathComponent(name)) }
        try! Data("readme".utf8).write(to: pack.appendingPathComponent("readme.txt"))
        let zip = base.appendingPathComponent("mystery.zip")
        let zipper = Process()
        zipper.executableURL = URL(fileURLWithPath: "/usr/bin/zip")
        zipper.arguments = ["-q", "-r", zip.path, "In here"]
        zipper.currentDirectoryURL = base
        try! zipper.run()
        zipper.waitUntilExit()
        check("the zip fixture was made", zipper.terminationStatus == 0)

        let looked = await maker.check(zip)
        check("the check says that it can be added", looked?.verdict == "maybe" && looked?.programs.first?.name == "Snow_Fun.exe" && looked?.text.contains("on the list") == false)
        let works = Works(library, maker, Diary(base.appendingPathComponent("diary"))), chosen = Chosen(library, maker, works), before = chosen.games.map(\.id), id = "win-snow-fun"
        chosen.add(zip)
        while works.current != nil { try? await Task.sleep(for: .milliseconds(50)) }
        let game = library.games.first { $0.id == id }
        check("a game without a recipe is made", library.apps[id] != nil && maker.trouble == nil && maker.unknown == nil && works.diary.jobs.first?.state == .done && works.diary.jobs.first?.title == "Snow Fun")
        check("it is named by what is in it", game?.title == "Snow Fun" && game?.isOwn == true && game?.year == nil && game?.origin == "Unknown maker" && library.apps[id]?.lastPathComponent == "Snow Fun.app")
        check("its page says what the trial showed", game?.known.contains("showed this picture") == true && game.flatMap(library.picture) != nil)
        check("it comes after the others, which stay where they were", chosen.games.map(\.id) == before + [id])
        check("the next start knows it too", Library(library.store).games.contains { $0.id == id })
        guard let game, let app = library.apps[id] else { return }
        check("its files are in the app, with what lay beside it", disk.fileExists(atPath: app.appendingPathComponent("Contents/Resources/game/readme.txt").path))
        check("it can be made again", await maker.make(from: zip, game: game) == id && maker.trouble == nil && library.games.filter { $0.id == id }.count == 1)

        chosen.show(id)
        let aside = base.appendingPathComponent("aside.app")    // as the Trash, which the tests leave alone
        try! disk.moveItem(at: app, to: aside)
        library.forget(game)
        check("a game that is taken away leaves the library", !library.games.contains { $0.id == id } && chosen.games.map(\.id) == before && chosen.game != nil && chosen.id != id)
        try! disk.moveItem(at: aside, to: app)
        library.refresh()
        check("and comes back with its app", library.games.contains(game) && chosen.games.last == game)
        try? disk.removeItem(at: app)
        library.forget(game)

        // Another version of a game with a recipe has that game's place.
        try! disk.moveItem(at: pack.appendingPathComponent("Snow_Fun.exe"), to: pack.appendingPathComponent("ski32.exe"))
        let count = library.games.count
        check("another version of a known game is made too", await maker.make(from: pack, game: nil) == "skifree" && maker.trouble == nil && library.games.count == count)
        let other = library.games.first { $0.id == "skifree" }
        check("and its page says that it is another", other?.isOwn == true && other?.known.contains("another version") == true && other?.title == "SkiFree" && other?.keys.isEmpty == false)
        check("the version that was tried takes the place back", await maker.make(from: ski, game: other) == "skifree" && library.games.first { $0.id == "skifree" }?.isOwn == false)
        try? disk.removeItem(at: base)
    }

    /// Re-making after the game's files changed must refresh the Application Support copy and keep saves.
    @MainActor static func staleRefresh(_ library: Library, _ maker: Maker, _ ski: URL, _ game: Game, _ check: Check) async {
        let disk = FileManager.default
        let fix = library.support.appendingPathComponent("fixtures/refresh")
        try? disk.removeItem(at: fix)
        func source(_ name: String, _ files: [String: String]) -> URL {
            let root = fix.appendingPathComponent(name)
            try! disk.createDirectory(at: root, withIntermediateDirectories: true)
            try! disk.copyItem(at: ski, to: root.appendingPathComponent("ski32.exe"))
            for (rel, text) in files {
                let path = root.appendingPathComponent(rel)
                try! disk.createDirectory(at: path.deletingLastPathComponent(), withIntermediateDirectories: true)
                try! Data(text.utf8).write(to: path)
            }
            return root
        }
        let one = source("one", ["data/base.txt": "v1", "data/old.txt": "old", "data/world.sav": "template"])
        let two = source("two", ["data/base.txt": "v2", "data/fresh.txt": "fresh", "data/world.sav": "template2"])
        check("the test recipe can be made", await maker.make(from: one, game: game) == "zztest" && maker.trouble == nil)
        let appManifest = library.folder.appendingPathComponent("Zz Test.app/Contents/Resources/game-manifest.json")
        let appText = (try? Data(contentsOf: appManifest)).flatMap { String(data: $0, encoding: .utf8) }
        check("the app records its original game files", appText?.contains("data/base.txt") == true && appText?.contains("sha256") == true)
        check("the support folder records them too", disk.fileExists(atPath: library.support.appendingPathComponent("zztest/.homeport-game.json").path))
        let place = library.support.appendingPathComponent("zztest/game")
        try? disk.createDirectory(at: place, withIntermediateDirectories: true)
        for (rel, text) in ["data/base.txt": "v1", "data/old.txt": "old", "data/world.sav": "PLAYER SAVE", "data/new.sav": "new save"] {
            let path = place.appendingPathComponent(rel)
            try! disk.createDirectory(at: path.deletingLastPathComponent(), withIntermediateDirectories: true)
            try! Data(text.utf8).write(to: path)
        }
        let beside = library.support.appendingPathComponent("zztest/registry.txt")
        try! Data("score".utf8).write(to: beside)
        check("re-making refreshes the game files", await maker.make(from: two, game: game) == "zztest" && maker.trouble == nil)
        let read = { (rel: String) in try? String(contentsOf: place.appendingPathComponent(rel), encoding: .utf8) }
        check("new and updated game files are used", read("data/base.txt") == "v2" && read("data/fresh.txt") == "fresh")
        check("stale game files are removed", read("data/old.txt") == nil)
        check("saves are kept", read("data/world.sav") == "PLAYER SAVE" && read("data/new.sav") == "new save")
        check("files beside the game folder are kept", (try? String(contentsOf: beside, encoding: .utf8)) == "score")
        try? disk.removeItem(at: library.folder.appendingPathComponent("Zz Test.app"))
        library.refresh()
        try? disk.removeItem(at: fix)
    }

    /// Re-making after the old app was deleted: the support manifest must still tell old originals from saves.
    @MainActor static func deletedAppRefresh(_ library: Library, _ maker: Maker, _ ski: URL, _ game: Game, _ check: Check) async {
        let disk = FileManager.default
        let fix = library.support.appendingPathComponent("fixtures/deleted")
        try? disk.removeItem(at: fix)
        try? disk.removeItem(at: library.support.appendingPathComponent("zztest"))
        func source(_ name: String, _ files: [String: String]) -> URL {
            let root = fix.appendingPathComponent(name)
            try! disk.createDirectory(at: root, withIntermediateDirectories: true)
            try! disk.copyItem(at: ski, to: root.appendingPathComponent("ski32.exe"))
            for (rel, text) in files {
                let path = root.appendingPathComponent(rel)
                try! disk.createDirectory(at: path.deletingLastPathComponent(), withIntermediateDirectories: true)
                try! Data(text.utf8).write(to: path)
            }
            return root
        }
        let one = source("one", ["data/base.txt": "v1", "data/old.txt": "old", "data/world.sav": "template"])
        let two = source("two", ["data/base.txt": "v2", "data/fresh.txt": "fresh", "data/world.sav": "template2"])
        let app = library.folder.appendingPathComponent("Zz Test.app")
        check("the game can be made first", await maker.make(from: one, game: game) == "zztest" && maker.trouble == nil)
        let supportManifest = library.support.appendingPathComponent("zztest/.homeport-game.json")
        check("the support manifest is written before the first run", disk.fileExists(atPath: supportManifest.path))
        let place = library.support.appendingPathComponent("zztest/game")
        for (rel, text) in ["data/base.txt": "v1", "data/old.txt": "old", "data/world.sav": "PLAYER SAVE", "data/new.sav": "new save"] {
            let path = place.appendingPathComponent(rel)
            try! disk.createDirectory(at: path.deletingLastPathComponent(), withIntermediateDirectories: true)
            try! Data(text.utf8).write(to: path)
        }
        try? disk.removeItem(at: app)
        library.refresh()
        check("the old app is gone before the re-make", library.apps["zztest"] == nil && disk.fileExists(atPath: supportManifest.path))
        check("re-making without the old app works", await maker.make(from: two, game: game) == "zztest" && maker.trouble == nil)
        let read = { (rel: String) in try? String(contentsOf: place.appendingPathComponent(rel), encoding: .utf8) }
        check("the manifest refresh replaces and removes stale originals", read("data/base.txt") == "v2" && read("data/fresh.txt") == "fresh" && read("data/old.txt") == nil)
        check("the manifest refresh keeps saves", read("data/world.sav") == "PLAYER SAVE" && read("data/new.sav") == "new save")
        try? disk.removeItem(at: app)
        try? disk.removeItem(at: library.support.appendingPathComponent("zztest"))
        library.refresh()
        try? disk.removeItem(at: fix)
    }

    /// A repack zip dropped on Homeport: refuse its decoy and list the layers, free tools and steps.
    @MainActor static func repackUnknown(_ library: Library, _ maker: Maker, _ check: Check) async {
        let disk = FileManager.default
        let base = library.support.appendingPathComponent("fixtures/repack")
        try? disk.removeItem(at: base)
        let pack = base.appendingPathComponent("RepackTest")
        try! disk.createDirectory(at: pack, withIntermediateDirectories: true)
        let decoy = Data([0x4d, 0x5a]) + Data(repeating: 0, count: 120)
        try! decoy.write(to: pack.appendingPathComponent("Step 1 - Disable Defender.exe"))
        let rar5 = Data([0x52, 0x61, 0x72, 0x21, 0x1a, 0x07, 0x01, 0x00]) + Data(repeating: 0, count: 80)
        try! rar5.write(to: pack.appendingPathComponent("Step 2 - Game.rar"))
        try! Data("Password: ocean\n".utf8).write(to: pack.appendingPathComponent("Password.txt"))
        let zip = base.appendingPathComponent("repack.zip")
        let zipper = Process(), quiet = Pipe()
        zipper.executableURL = URL(fileURLWithPath: "/usr/bin/zip")
        zipper.arguments = ["-q", "-r", zip.path, "RepackTest"]
        zipper.currentDirectoryURL = base
        zipper.standardOutput = quiet
        zipper.standardError = quiet
        try! zipper.run()
        zipper.waitUntilExit()
        check("the repack fixture was made", zipper.terminationStatus == 0)
        _ = await maker.make(from: zip, game: nil)
        let report = maker.unknown
        check("a repack zip opens the report", report != nil && maker.trouble == nil)
        check("the repack is refused, not treated as the game", report?.verdict == "unpack" && report?.title == "This is a repack, not the game" && report?.programs.isEmpty == true)
        check("the guidance lists the layers", report?.layers?.contains { $0.format.contains("RAR5") } == true && report?.layers?.contains { $0.format.contains("Defender") } == false)
        check("the guidance names tools and steps", report?.tools?.contains("unar/lsar") == true && report?.steps?.contains { $0.contains("lsar") } == true)
        check("the report names what to leave alone", report?.steps?.contains { $0.contains("Do not run") && $0.contains("Step 1 - Disable Defender.exe") } == true)
        check("it says where the password is, not what it is", report?.text.contains("Password.txt") == true && report?.text.contains("ocean") == false)
        _ = await maker.make(from: pack.appendingPathComponent("Step 1 - Disable Defender.exe"), game: nil)
        check("a dropped decoy exe is refused too", maker.unknown?.verdict == "unpack" && maker.unknown?.title == "This is a repack, not the game" && maker.unknown?.programs.isEmpty == true)
        maker.unknown = nil
        try? disk.removeItem(at: base)
    }

    /// A listed game two archives deep, beside a decoy: Homeport opens both by itself and makes the app.
    @MainActor static func repackMade(_ library: Library, _ maker: Maker, _ ski: URL, _ check: Check) async {
        let disk = FileManager.default
        let base = library.support.appendingPathComponent("fixtures/layers")
        try? disk.removeItem(at: base)
        try! disk.createDirectory(at: base.appendingPathComponent("Pack"), withIntermediateDirectories: true)
        try! disk.copyItem(at: ski, to: base.appendingPathComponent("ski32.exe"))
        try! Data([0x4d, 0x5a]).write(to: base.appendingPathComponent("Pack/Step 1 - Disable Defender.exe"))
        for (archive, inside) in [("Pack/Step 2 - Game.zip", "ski32.exe"), ("layers.zip", "Pack")] {
            let zipper = Process()
            zipper.executableURL = URL(fileURLWithPath: "/usr/bin/zip")
            zipper.arguments = ["-q", "-r", archive, inside]
            zipper.currentDirectoryURL = base
            try! zipper.run()
            zipper.waitUntilExit()
        }
        let first = await maker.check(base.appendingPathComponent("layers.zip"))
        check("the check of a repack offers to unpack it", first?.verdict == "unpack" && first?.opens == true)
        let made = await maker.make(from: base.appendingPathComponent("layers.zip"), game: nil)
        check("a game inside two archives is unpacked and made", made == "skifree" && maker.trouble == nil && maker.unknown == nil)
        check("the opened layers are in the diagnostics", maker.diagnostics.contains("Step 2 - Game.zip"))
        try? disk.removeItem(at: base)
    }

    /// An app that Homeport did not make with the same name is refused and left alone.
    @MainActor static func foreignApp(_ library: Library, _ maker: Maker, _ ski: URL, _ game: Game, _ check: Check) async {
        let disk = FileManager.default
        let fix = library.support.appendingPathComponent("fixtures/foreign")
        try? disk.removeItem(at: fix)
        try! disk.createDirectory(at: fix.appendingPathComponent("data"), withIntermediateDirectories: true)
        try! disk.copyItem(at: ski, to: fix.appendingPathComponent("ski32.exe"))
        try! Data("v1".utf8).write(to: fix.appendingPathComponent("data/base.txt"))
        let foreign = library.folder.appendingPathComponent("Zz Test.app")
        try? disk.removeItem(at: foreign)
        try! disk.createDirectory(at: foreign.appendingPathComponent("Contents"), withIntermediateDirectories: true)
        try! Data("keep".utf8).write(to: foreign.appendingPathComponent("marker"))
        _ = await maker.make(from: fix, game: game)
        check("a foreign app with the same name is refused", maker.trouble != nil && maker.trouble?.text.contains("already something else called Zz Test.app") == true)
        check("the foreign app is left alone", (try? String(contentsOf: foreign.appendingPathComponent("marker"), encoding: .utf8)) == "keep")
        maker.trouble = nil
        try? disk.removeItem(at: foreign)
        library.refresh()
        try? disk.removeItem(at: fix)
    }

    /// A game for 64-bit Windows, with a DLL of its own: wide_game.cpp. It says what it finds, and counts its starts in save.dat.
    @MainActor static func wide(_ library: Library, _ maker: Maker, _ folder: URL, _ game: Game, _ check: Check) async {
        let disk = FileManager.default, home = library.support.appendingPathComponent("wide-home"), place = home.appendingPathComponent("Library/Application Support/zzwide/game")
        func play(_ runner: String = "zzwide") -> (Int32, String) {
            let program = Process(), said = Pipe()
            program.executableURL = library.apps["zzwide"]!.appendingPathComponent("Contents/MacOS/\(runner)")
            program.arguments = ["--clock", "virtual", "--quit", "1500"]
            program.environment = ["HOME": home.path, "SDL_VIDEO_DRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy", "RR95_DEBUG_OUTPUT": "1"]
            program.standardOutput = said
            program.standardError = said
            try! program.run()
            DispatchQueue.global().asyncAfter(deadline: .now() + 60) { if program.isRunning { program.terminate() } }
            let text = String(decoding: said.fileHandleForReading.readDataToEndOfFile(), as: UTF8.self)
            program.waitUntilExit()
            return (program.terminationStatus, text)
        }
        let known = await maker.check(folder)
        check("a 64-bit game is checked like any other", known?.verdict == "listed" && known?.programs.first?.machine == "64-bit x86" && known?.programs.first?.found.contains { $0.state == "missing" } == false)
        check("a 64-bit game is made into an app", await maker.make(from: folder, game: nil) == "zzwide" && maker.trouble == nil && library.picture(game) != nil)
        guard library.apps["zzwide"] != nil else { return print(maker.trouble?.detail ?? "") }
        check("its DLL is converted with it", maker.diagnostics.contains("64-bit:") && maker.diagnostics.contains("module_one.dll"))
        try! disk.createDirectory(at: home, withIntermediateDirectories: true)
        let (code, text) = play()
        check("it runs, and finds its files and its DLL", code == 0 && text.components(separatedBy: "ok      ").count == 6 && !text.contains("FAILED") && text.contains("starts 0x0000000000000001"))
        check("it asks its setup, a program for 32-bit Windows", text.contains("number 0x0000000000000000"))
        let offered = library.setUps["zzwide"] ?? []
        check("Homeport offers its setup", offered.map(\.title) == ["Set up"] && offered.first?.program.lastPathComponent == "zzwide-1" && (library.setUps["skifree"] ?? []).isEmpty)
        let set = play("zzwide-1")
        check("the setup runs by itself too", set.0 == 0 && set.1.contains("ok      the setup keeps a number"))
        let save = { try? String(contentsOf: place.appendingPathComponent("save.dat"), encoding: .utf8) }
        check("its save is in its own folder", save() == "1" && disk.fileExists(atPath: place.appendingPathComponent("data/level.txt").path))
        check("a 64-bit game can be made again", await maker.make(from: folder, game: game) == "zzwide" && maker.trouble == nil)
        let more = play().1
        check("and goes on from its save", more.contains("starts 0x0000000000000002") && save() == "2")
        check("with what the setup has set", more.contains("number 0x0000000000000001"))
        let stopping = Task { await maker.make(from: folder, game: game) }
        while maker.working == nil { await Task.yield() }
        while !maker.step.hasPrefix("Building"), maker.working != nil { try? await Task.sleep(for: .milliseconds(2)) }
        let building = maker.step.hasPrefix("Building")
        maker.stop()
        check("it can be stopped while it is built", await stopping.value == nil && building && maker.trouble == nil && maker.working == nil && library.apps["zzwide"] != nil)
        try? disk.removeItem(at: library.apps["zzwide"]!)
        library.refresh()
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
        write("kit-log.txt", "== 2026-12-28 10:20:30 no answer for 10 seconds\n")
        write("pipelines-12.bin", "shaders")
        write("pipelines-12.bin.new", "shaders")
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

    /// Saves outside the game's own folder, by the list that the kit writes: kit/src/platform/posix/places.c, tests/python/test_places.py.
    @MainActor static func placesElsewhere(_ library: Library, _ game: Game, _ check: Check) {
        let disk = FileManager.default, home = library.folder.deletingLastPathComponent().appendingPathComponent("a home"), support = home.appendingPathComponent("Library/Application Support")
        func put(_ path: String, _ text: String) {
            let file = home.appendingPathComponent(path)
            try! disk.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
            try! Data(text.utf8).write(to: file)
        }
        func read(_ path: String) -> String? { try? String(contentsOf: home.appendingPathComponent(path), encoding: .utf8) }
        let saves = Saves(game.id, app: library.apps[game.id], support: support), own = "Library/Application Support/\(game.id)"
        try! disk.createDirectory(at: saves.place, withIntermediateDirectories: true)
        try! disk.copyItem(at: saves.original!, to: saves.place.appendingPathComponent("game"))
        put("Library/Application Support/Team/This Game/user1.dat", "far")
        put("Library/Application Support/Team/This Game/Player.log", "started")
        put("Library/Application Support/Team/Other Game/user1.dat", "not ours")
        put("Library/Application Support/Another/settings", "not ours")
        put("Library/Application Support/second/.homeport-game.json", "{}")
        put("Documents/My Games/This Game/Saves/one.sav", "one")
        put("Documents/letter.txt", "the player's")
        put("Documents/this.sav", "right in Documents")
        check("nothing outside counts until the game writes it down", saves.files().isEmpty)
        put("\(own)/kit-places.txt", ["folder\tLibrary/Application Support/Team", "folder\tLibrary/Application Support/Team/This Game", "folder\tDocuments/My Games/This Game",
            "file\tDocuments/this.sav", "file\tDocuments/gone.sav", "file\tLibrary/Application Support/Another/settings", "folder\tLibrary/Application Support/second", "folder\tLibrary/Application Support/Homeport",
            "folder\tDocuments/../.ssh", "folder\tPictures/x", "folder\tLibrary/Application Support/com.apple.TCC", "nonsense"].joined(separator: "\n") + "\n")
        let mine: Set<String> = ["~/Library/Application Support/Team/This Game/user1.dat", "~/Documents/My Games/This Game/Saves/one.sav", "~/Documents/this.sav"]
        check("saves in Documents and in AppData are found, and nobody else's", Set(saves.files().map(\.path)) == mine)
        check("they are named as a player knows them", mine.map(Saves.shown).sorted() == ["Documents/My Games/This Game/Saves/one.sav", "Documents/this.sav", "Team/This Game/user1.dat"])
        let backup = try! saves.backUp("mine")!
        put("Library/Application Support/Team/This Game/user1.dat", "further")
        put("Library/Application Support/Team/This Game/user2.dat", "new")
        try! saves.restore(backup)
        check("they go back with the others", read("Library/Application Support/Team/This Game/user1.dat") == "far" && read("Library/Application Support/Team/This Game/user2.dat") == nil && read("Documents/this.sav") == "right in Documents")
        try! saves.startAgain()
        check("starting again takes only them away", saves.files().isEmpty && read("Library/Application Support/Team/Other Game/user1.dat") == "not ours" && read("Documents/letter.txt") == "the player's")
        for path in ["\(own)/kit-places.txt", "Documents/My Games/This Game"] { try! disk.removeItem(at: home.appendingPathComponent(path)) }
        var strange = false
        do { try saves.restore(backup) } catch Saves.Trouble.elsewhere(let folder) { strange = folder == "Team/This Game" || folder == "Documents" } catch {}
        check("a copy does not write into a folder that the game has not used here", strange && read("Library/Application Support/Team/This Game/user1.dat") == nil)
        for path in ["Library/Application Support/Team"] { try! disk.removeItem(at: home.appendingPathComponent(path)) }
        try! saves.restore(backup)
        check("where nothing is yet it does, and they are found again", Set(saves.files().map(\.path)) == mine && read("Library/Application Support/Team/This Game/user1.dat") == "far")
    }

    /// What a game writes down when it does not answer: kit/src/window/quiet.c, tests/kit/quiet.c.
    @MainActor static func freezes(_ library: Library, _ check: Check) {
        let support = library.support.appendingPathComponent("freezes"), file = Freeze.file("one", support)
        try! FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try! """
            left over from an entry that was cut
            == 2026-12-28 10:20:30 no answer for 10 seconds
            The main thread is waiting.
              thread 0x104 waits for the lock at 0x403000
            == 2026-12-28 10:20:37 answers again after 17 seconds
            == 2026-12-28 11:05:00 no answer for 10 seconds
            == something else entirely
            """.write(to: file, atomically: true, encoding: .utf8)
        let found = Freeze.all(["one", "none"], support)
        check("times without an answer are read, the newest first", found.count == 2 && found[0].over == nil && found[1].over == 17 && found[1].waited == 10 && found[1].text.contains("0x403000"))
        check("a long load is not called a fault", found[1].words(true).contains("probably loading") && found[0].words(true).contains("may still be loading") && found[0].words(false).contains("closed"))
        Freeze.forget("one", support)
        check("they can be cleared", Freeze.all(["one"], support).isEmpty)
    }

    @MainActor static func rating(_ game: Game, _ check: Check) {
        var answer = HowItRuns(game, chip: "Apple M2 Pro", memory: 16 << 30, system: OperatingSystemVersion(majorVersion: 27, minorVersion: 1, patchVersion: 2), homeport: "0.1")
        check("without an answer there is no form", answer.url == nil)
        answer.rating = .problems
        answer.note = "50% & more #1?\nSaved in /Users/some name/Games/save.dat and ~/x, from C:\\Games\\a.exe, file:///Volumes/USB/b. 1/2 speed and/or slow"
        let parts = URLComponents(url: answer.url!, resolvingAgainstBaseURL: false)!, got = Dictionary(uniqueKeysWithValues: parts.queryItems!.map { ($0.name, $0.value ?? "") })
        check("the form is Homeport's own", parts.scheme == "https" && parts.host == "github.com" && parts.path == "/KwaminaWhyte/homeport/issues/new" && got["template"] == "how-it-runs.yml")
        check("it holds what was said and nothing else", Set(got.keys) == ["template", "title", "game", "rating", "exe", "chip", "memory", "macos", "homeport", "note"] && got["title"] == "How it runs: SkiFree"
              && got["rating"] == "Playable with problems" && got["exe"] == "3572d3757638bc1a" && got["chip"] == "Apple M2 Pro" && got["memory"] == "16 GB" && got["macos"] == "27.1" && got["homeport"] == "0.1")
        let note = got["note"]!
        check("places of files are taken out of the note", note.hasPrefix("50% & more #1?\nSaved in (a file)") && !["Users", "Games", "Volumes", "~"].contains(where: note.contains) && note.hasSuffix("1/2 speed and/or slow"))
        let own = HowItRuns(game), all = own.fields.map(\.value).joined(separator: " ")
        check("nothing says whose Mac it is", !all.contains(NSUserName()) && !all.contains(NSHomeDirectory()) && !all.contains(ProcessInfo.processInfo.hostName) && own.chip.hasPrefix("Apple"))
        answer.note = String(repeating: "ü", count: 5000)
        check("a long note still fits in an address", HowItRuns.clean(answer.note).count == HowItRuns.mostNote && answer.url!.absoluteString.utf8.count < 8000)
    }

    @MainActor static func mac(_ library: Library, _ maker: Maker, _ ski: URL, _ check: Check) async {
        let here = await Task.detached { [parts = library.parts, folder = library.folder] in MacCheck.facts(parts: parts, folder: folder, controllers: []) }.value
        let now = MacCheck(here)
        check("this Mac has what Homeport packs and calls", here.parts.isEmpty && here.broken.isEmpty && here.tools.isEmpty && here.silicon && (here.free ?? 0) > 0 && here.memory > 0)
        check("no controller is worth a word, and is no fault", now.items.last?.state == .note && !now.missing.contains { $0.id == "controllers" })
        var facts = MacCheck.Facts(system: OperatingSystemVersion(majorVersion: 26, minorVersion: 5, patchVersion: 0), memory: 4 << 30, free: 1_000_000_000, tools: ["codesign"], parts: ["compiler/bin/clang"])
        let bad = MacCheck(facts)
        check("each missing thing has the button that helps", bad.missing.map(\.id) == ["macos", "tools", "parts", "disk"] && bad.missing.map(\.fix) == [.update, .update, .homeport, .storage] && bad.title == "4 things are missing")
        facts.system.majorVersion = 27; facts.tools = []; facts.parts = []; facts.free = 90_000_000_000
        check("little memory stops nothing", MacCheck(facts).missing.isEmpty && MacCheck(facts).items.first { $0.id == "memory" }?.state == .note)
        check("a program that is named must be there", MacCheck.missingTools(library.parts, ["HOMEPORT_TOOL_SIPS": "/nowhere/sips"]) == ["sips"] && MacCheck.missingTools(library.parts, [:]).isEmpty)
        setenv("HOMEPORT_TOOL_CODESIGN", "/nowhere/codesign", 1)
        _ = await maker.make(from: ski, game: library.games.first { $0.id == "skifree" })
        unsetenv("HOMEPORT_TOOL_CODESIGN")
        check("a game that fails for that points to the check", maker.trouble?.mac == true && maker.trouble?.text.contains("codesign") == true && maker.trouble?.detail.contains("xcode-select") == false)
        maker.trouble = nil
    }

    @MainActor static func settings(_ library: Library, _ check: Check) {
        var mine = GameSettings()
        check("settings are the usual ones at first", GameSettings.read("other", library.support) == mine && library.modern.contains("skifree"))
        mine.full = true; mine.volume = 30; mine.pads = GameSettings.controller
        mine.keys = [.init(from: "W", to: "Up"), .init(from: "=", to: "Space"), .init(from: "", to: "")]
        try! mine.write("other", library.support)
        let read = GameSettings.read("other", library.support)
        check("they are kept", read.full && !read.smooth && read.volume == 30 && read.keys.map(\.from) == ["W", "="] && read.pads.count == GameSettings.controller.count)
        check("a game may use the network until the player says no", read.network && GameSettings("network\t0\n").network == false && GameSettings().text.contains("network") == false)
        mine.network = false
        try! mine.write("other", library.support)
        check("and that is kept, and read by the game", !GameSettings.read("other", library.support).network && mine.text.contains("\nnetwork\t0\n") && mine.reset.network)
        check("a game that is made now can be kept off it", library.shutting.contains("skifree"))
        let elsewhere = library.folder.deletingLastPathComponent().appendingPathComponent("elsewhere")
        try! FileManager.default.createDirectory(at: elsewhere, withIntermediateDirectories: true)
        let old = library.folder
        check("the games move to another folder", library.use(elsewhere).isEmpty && library.apps["skifree"]?.path.contains("elsewhere") == true && library.use(old).isEmpty)
        check("the folder is kept in the test's own preferences", library.store.persistentDomain(forName: UserDefaults.standard.string(forKey: "store")!)?["folder"] as? String == old.path)
        library.store.removeObject(forKey: "folder")
    }
}
