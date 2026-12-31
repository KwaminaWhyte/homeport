import SwiftUI

/// More of pictures.swift: what players have around their games. The home folder is one that pictures.sh made.
extension Pictures {
    static let back = Color(red: 0.07, green: 0.045, blue: 0.11)

    @MainActor static func player(_ chosen: Chosen, _ out: URL) {
        let home = FileManager.default.homeDirectoryForCurrentUser
        precondition(home.path.contains("/T/") || home.path.contains("tmp"), "not the player's own home folder: \(home.path)")
        copies(chosen, home, out)
        playtime(chosen, out)
        picture(LimitsView(chosen: chosen), 1080, 1120, out.appendingPathComponent("limits.png"))
        ends(chosen, out)
    }

    @MainActor static func picture(_ view: some View, _ width: CGFloat, _ height: CGFloat, _ file: URL, light: Bool = false) {
        save(view.foregroundStyle(Look.cream).background(back).environment(Pointer()), CGSize(width: width, height: height), file, light)
    }

    @MainActor private static func copies(_ chosen: Chosen, _ home: URL, _ out: URL) {
        let skifree = chosen.games.first { $0.id == "skifree" }!, keeper = chosen.keeper, disk = FileManager.default
        let panel = { SavesPanel(game: skifree, chosen: chosen).panel(24).padding(20) }
        picture(panel(), 680, 560, out.appendingPathComponent("saves-none.png"))
        let place = chosen.library.support.appendingPathComponent("skifree")
        for (path, text) in [("game/entpack.ini", "[ski]\nscore=812"), ("registry.txt", "score 812")] {
            try! disk.createDirectory(at: place.appendingPathComponent(path).deletingLastPathComponent(), withIntermediateDirectories: true)
            try! Data(text.utf8).write(to: place.appendingPathComponent(path))
        }
        let folder = home.appendingPathComponent("Backup Disk/A folder with a rather long name for the copies of all my old games")
        try! disk.createDirectory(at: folder, withIntermediateDirectories: true)
        keeper.use(folder)
        let there = keeper.copies("skifree")!
        for n in 0..<5 {
            try! Data("score \(n)".utf8).write(to: place.appendingPathComponent("registry.txt"))
            _ = try! there.make()
        }
        try! disk.createDirectory(at: there.place.appendingPathComponent("half a copy"), withIntermediateDirectories: true)
        for light in [false, true] { picture(panel(), 680, 1000, out.appendingPathComponent("saves-copies-\(light ? "light" : "dark").png"), light: light) }
        try! disk.moveItem(at: folder, to: home.appendingPathComponent("Backup Disk/away"))
        let done = keeper.copy(["skifree"])
        var over = false
        Task { await done.value; over = true }
        while !over { RunLoop.main.run(until: Date().addingTimeInterval(0.05)) }
        picture(panel(), 680, 760, out.appendingPathComponent("saves-copies-trouble.png"))
        keeper.use(nil)
    }

    /// Some hours for the first games of the list. Only those that pictures.sh finds in GAMES can be played.
    @MainActor private static func playtime(_ chosen: Chosen, _ out: URL) {
        let library = chosen.library, disk = FileManager.default, now = Int(Date().timeIntervalSince1970)
        let view = { LibraryView(library: library, maker: chosen.maker, chosen: chosen, diary: chosen.diary, times: chosen.times) }
        for (n, game) in chosen.games.prefix(12).enumerated() {
            let file = Playtime.file(game.id, library.support), long = [402_000, 90_000, 31_000, 9_000, 4_000, 700, 30][min(n, 6)]
            try! disk.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
            try! (String(format: "%010d %010d\n", now - 86400 * 40, now - 86400 * 40 + long) + (n % 2 == 0 ? String(format: "%010d %010d\n", now - 5400, now - 1200) : "")).write(to: file, atomically: true, encoding: .utf8)
        }
        wait { await chosen.times.look() }
        picture(PlaytimePanel(chosen: chosen, times: chosen.times).padding(28), 1080, 780, out.appendingPathComponent("playtime.png"))
        picture(view(), 1080, 760, out.appendingPathComponent("library.png"))
        UserDefaults.standard.set(true, forKey: "muteWaiting")
        picture(view(), 1080, 760, out.appendingPathComponent("library-muted.png"))
        UserDefaults.standard.removeObject(forKey: "muteWaiting")
        let skifree = chosen.games.first { $0.id == "skifree" }!
        for tab in [Tab.play, .settings] where library.apps["skifree"] != nil {
            chosen.show("skifree")
            chosen.tab = tab
            picture(GamePage(game: skifree, chosen: chosen), 1080, 640, out.appendingPathComponent("game-\(tab).png"))
        }
        picture(RenewalView(game: skifree, chosen: chosen, library: library).padding(20), 460, 260, out.appendingPathComponent("convert-again.png"))
        picture(SettingsPanel(game: skifree, chosen: chosen, library: library).panel(24).padding(20), 680, 620, out.appendingPathComponent("settings.png"))
        picture(TermsView(terms: .init(id: "1", name: "setup.exe", text: "End User Licence Agreement\n\n" + String(repeating: "By installing this game you agree to play it on one computer at a time, and not to sell copies of it.\n\n", count: 12))) { _ in }, 620, 560, out.appendingPathComponent("terms.png"))
        picture(Preferences(library: library, chosen: chosen, height: 2400), 560, 2400, out.appendingPathComponent("preferences.png"))
        picture(GamePage(game: chosen.games.first { $0.id == "murk" }!, chosen: chosen), 1080, 640, out.appendingPathComponent("game-not-made.png"))
        let asked = library.support.appendingPathComponent("skifree/not converted")
        try! FileManager.default.createDirectory(at: asked, withIntermediateDirectories: true)
        try! "\(String(repeating: "a", count: 64)) /game/late.dll\n".write(to: asked.appendingPathComponent("list.txt"), atomically: true, encoding: .utf8)
        try! Data("MZ".utf8).write(to: asked.appendingPathComponent("\(String(repeating: "a", count: 64)).dll"))
        picture(VStack(spacing: 20) {
            NetworkChoice(game: chosen.games.first { $0.id == "murk" }!, support: library.support, chosen: chosen)
            RenewalView(game: skifree, chosen: chosen, library: library)
        }.padding(20), 520, 320, out.appendingPathComponent("before-and-after.png"))
        picture(VStack(spacing: 22) {
            ForEach([nil, 40, 50, 144], id: \.self) { LimitRow(limit: .constant($0), display: 120) }
            LimitRow(limit: .constant(40), display: 60)
        }.padding(22).panel(24).padding(20), 680, 420, out.appendingPathComponent("frame-limit.png"))
        picture(MenuBarChoice().padding(16).panel(18).padding(28), 560, 130, out.appendingPathComponent("menu-bar-choice.png"))
        var raised = Workload(UserDefaults(), physical: 18 << 30, cores: 11)
        let usual = raised
        raised.memory = 2500; raised.jobs = 11
        picture(VStack(spacing: 22) {
            ForEach([usual, raised], id: \.memory) { one in VStack(alignment: .leading, spacing: 12) { WorkloadRows(workload: .constant(one)) }.padding(16).panel(18) }
        }.font(.system(size: 14)).padding(28), 560, 520, out.appendingPathComponent("making-games.png"))
        let menu = NSHostingMenu(rootView: RecentMenu(library: library, chosen: chosen, diary: chosen.diary, times: chosen.times) {})
        menu.update()
        print("the menu: " + menu.items.map { $0.isSeparatorItem ? "---" : $0.title }.joined(separator: " | "))
        chosen.tab = .play
    }

    @MainActor private static func ends(_ chosen: Chosen, _ out: URL) {
        let skifree = chosen.games.first { $0.id == "skifree" }!, file = LastTime.file("skifree", chosen.library.support)
        for (name, told) in [("stopped", "converted program stopped: it called NoSuchCall in KERNEL32 from 0x401000, which the bridge does not have yet\n"), ("crashed", ""),
                             ("long", "message \"Error\": \(String(repeating: "The file could not be opened. ", count: 40))\nconverted program ended with exit code 1\n")] {
            try! "== 999999 \(Int(Date().timeIntervalSince1970) - 60)\n\(told)".write(to: file, atomically: true, encoding: .utf8)
            wait { await chosen.ends.look() }
            picture(LastTimeView(game: skifree, chosen: chosen, ends: chosen.ends).padding(20), 460, 220, out.appendingPathComponent("ended-\(name).png"))
        }
        if chosen.library.apps["skifree"] != nil { picture(GamePage(game: skifree, chosen: chosen), 1080, 640, out.appendingPathComponent("game-ended.png")) }
        chosen.ends.forget("skifree")
    }

    @MainActor private static func wait(_ work: @escaping @MainActor () async -> Void) {
        var over = false
        Task { await work(); over = true }
        while !over { RunLoop.main.run(until: Date().addingTimeInterval(0.05)) }
    }
}
