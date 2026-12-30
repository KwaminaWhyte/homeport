import AppKit
import SwiftUI

/// pictures.sh: draws Homeport's screens into PNG files without a window on the screen, to look at them after a change.
@main struct Pictures {
    @MainActor static func main() {
        let out = URL(fileURLWithPath: CommandLine.arguments[1])
        NSApplication.shared.setActivationPolicy(.prohibited)
        Older.pretended = ProcessInfo.processInfo.environment["LOOK"] == "older"
        save(Moods().environment(Pointer()), CGSize(width: 1240, height: 230), out.appendingPathComponent("moods.png"))
        let library = Library(), maker = Maker(library)
        let works = Works(library, maker, Diary(FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)))
        let chosen = Chosen(library, maker, works)
        screens(chosen, out)
        player(chosen, out)
        window(chosen, out)
        for file in CommandLine.arguments.dropFirst(2) { // a report as `make_game.py check` prints it
            struct Line: Decodable { let checked: Report }
            guard let data = try? Data(contentsOf: URL(fileURLWithPath: file)), let line = try? JSONDecoder().decode(Line.self, from: data) else { print("not a report: \(file)"); exit(1) }
            chosen.report = line.checked
            chosen.report?.copy = URL(fileURLWithPath: "/" + line.checked.name) // the player's copy, which the buttons need
            let name = URL(fileURLWithPath: file).deletingPathExtension().lastPathComponent
            save(CheckView(chosen: chosen, diary: chosen.diary).background(Color(red: 0.07, green: 0.045, blue: 0.11)).environment(Pointer()),
                 CGSize(width: 1080, height: 860), out.appendingPathComponent("check-\(name).png"))
        }
    }

    /// The Mac check, the rating and what games wrote down, with made-up facts. Homeport is always dark, so the pictures of a Mac
    /// that is set to light must look the same.
    @MainActor static func screens(_ chosen: Chosen, _ out: URL) {
        let skifree = chosen.games.first { $0.id == "skifree" }!
        let good = MacCheck(MacCheck.Facts(system: OperatingSystemVersion(majorVersion: 27, minorVersion: 1, patchVersion: 0), chip: "Apple M2", memory: 16 << 30, free: 214 << 30, controllers: ["Test Controller"]))
        let bad = MacCheck(MacCheck.Facts(system: OperatingSystemVersion(majorVersion: 27, minorVersion: 1, patchVersion: 0), chip: "Apple M1", memory: 8 << 30, free: 1 << 30, tools: ["codesign"], parts: ["compiler/bin/clang", "tools/7zz"]))
        var answer = HowItRuns(skifree, chip: "Apple M2", memory: 16 << 30, system: OperatingSystemVersion(majorVersion: 27, minorVersion: 1, patchVersion: 0), homeport: "0.1")
        answer.rating = .problems
        answer.note = "The snow monster comes too soon. My notes are in /Users/me/notes.txt."
        let log = """
            == 2026-12-28 10:20:30 no answer for 10 seconds
            The main thread is waiting. It is in:
               1  nanosleep (libsystem_c.dylib)
            The game's own threads:
              thread 0x104 waits for the lock at 0x403000, which thread 0x204 holds (for 9.9 seconds so far)
            == 2026-12-28 10:20:37 answers again after 17 seconds
            == 2026-12-28 11:05:00 no answer for 10 seconds
            """
        let freezes = Array(Freeze.read(log, "skifree").reversed()), file = Freeze.file("skifree", chosen.library.support) // pictures.sh gives a home folder of its own
        try! FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try! log.write(to: file, atomically: true, encoding: .utf8)
        chosen.diary.jobs = [Job(game: "murk", title: "Murk", state: .failed, date: Date().addingTimeInterval(-900), text: "The disk is full.", detail: "[Errno 28] No space left on device", mac: true),
                             Job(game: "skifree", title: "SkiFree", state: .done, date: Date().addingTimeInterval(-5000), seconds: 6)]
        let back = Color(red: 0.07, green: 0.045, blue: 0.11)
        if chosen.library.apps["skifree"] != nil {
            chosen.show("skifree")
            save(GamePage(game: skifree, chosen: chosen).foregroundStyle(Look.cream).background(back).environment(Pointer()), CGSize(width: 1080, height: 640), out.appendingPathComponent("game.png"))
        }
        for light in [false, true] {
            let name = { (what: String) in out.appendingPathComponent("\(what)-\(light ? "light" : "dark").png") }
            for (what, found) in [("mac-good", good), ("mac-missing", bad)] {
                save(CheckMacView(chosen: chosen, mac: MacLook(chosen.library, found: found), looks: false).foregroundStyle(Look.cream).background(back).environment(Pointer()), CGSize(width: 1080, height: 760), name(what), light)
            }
            save(HowItRunsView(game: skifree, chosen: chosen, answer: answer) {}.background(back), CGSize(width: 540, height: 615), name("rating"), light)
            save(ActivityView(chosen: chosen, works: chosen.works, maker: chosen.maker, diary: chosen.diary, times: chosen.times, freezes: freezes, reading: freezes[1].id).foregroundStyle(Look.cream).background(back).environment(Pointer()), CGSize(width: 1080, height: 700), name("activity"), light)
            save(Welcome(chosen: chosen, mac: MacLook(chosen.library, found: bad)).foregroundStyle(Look.cream).background(back).environment(Pointer()), CGSize(width: 1080, height: 720), name("welcome-missing"), light)
            save(TroubleView(trouble: .init(game: "murk", text: "The disk is full.", detail: "[Errno 28] No space left on device", mac: true), again: {}, mac: {}, anyway: nil) {}.padding(20).foregroundStyle(Look.cream).background(back), CGSize(width: 460, height: 146), name("trouble"), light)
        }
    }

    struct GamePage: View {
        let game: Game, chosen: Chosen
        @Namespace private var space
        var body: some View { // it fades when it is swiped away, so it needs its place in a row
            ScrollView(.horizontal) { GameView(game: game, library: chosen.library, maker: chosen.maker, chosen: chosen, held: nil, space: space).frame(width: 1080, height: 640) }
        }
    }

    struct Moods: View {
        var body: some View {
            HStack(spacing: 20) {
                ForEach(Cat.Mood.allCases, id: \.self) { mood in
                    VStack(spacing: 12) {
                        Porthole(size: 140, mood: mood, alive: false)
                        Text("\(mood)").font(Look.label(14))
                    }
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity).background(Color(red: 0.07, green: 0.045, blue: 0.11))
        }
    }

    @MainActor static func save(_ view: some View, _ size: CGSize, _ file: URL, _ light: Bool = false) {
        let window = NSWindow(contentRect: CGRect(origin: .zero, size: size), styleMask: [.borderless], backing: .buffered, defer: false)
        window.appearance = NSAppearance(named: light ? .aqua : .darkAqua)
        let host = NSHostingView(rootView: view.frame(width: size.width, height: size.height).preferredColorScheme(.dark))
        window.contentView = host
        host.layoutSubtreeIfNeeded()
        RunLoop.main.run(until: Date().addingTimeInterval(0.6)) // springs settle
        guard let picture = host.bitmapImageRepForCachingDisplay(in: host.bounds) else { print("no picture"); exit(1) }
        host.cacheDisplay(in: host.bounds, to: picture)
        try! picture.representation(using: .png, properties: [:])!.write(to: file)
        print(file.path)
    }
}
