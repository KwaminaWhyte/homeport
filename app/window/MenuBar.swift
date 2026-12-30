import SwiftUI

/// The games played last, in the Mac's menu bar. Off until the player wants it.
struct RecentMenu: View {
    static let key = "menuBar"
    @ObservedObject var library: Library
    @ObservedObject var chosen: Chosen
    @ObservedObject var diary: Diary
    @ObservedObject var times: Times
    let open: () -> Void // Homeport's window

    var body: some View {
        let games = times.recent(library, diary)
        if games.isEmpty { Text(library.apps.isEmpty ? "No games yet" : "Nothing played yet") } else {
            Text("Played last") // a Section would put lines of its own around it
            ForEach(games) { game in
                Button(chosen.running.contains(game.id) ? "\(game.title) (open)" : game.title) { chosen.play(game, failed: open) }
            }
        }
        Divider()
        Button("Open Homeport", action: open)
        Button("Quit Homeport") { NSApp.terminate(nil) }
    }
}

/// The menu with what it needs of the scenes.
struct RecentMenuItem: View {
    let library: Library, chosen: Chosen
    @Environment(\.openWindow) private var window
    var body: some View {
        RecentMenu(library: library, chosen: chosen, diary: chosen.diary, times: chosen.times) {
            window(id: "main")
            NSApp.activate()
        }
    }
}

/// In Homeport's settings.
struct MenuBarChoice: View {
    @AppStorage(RecentMenu.key) private var on = false

    var body: some View {
        HStack(spacing: 16) {
            VStack(alignment: .leading, spacing: 2) {
                Text("Show the games you played last")
                Text("Homeport then stays open when you close its window. Quit it from its menu.").font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
            }
            Spacer(minLength: 0)
            Toggle("Show the games you played last in the menu bar", isOn: $on).labelsHidden().toggleStyle(.switch)
        }
    }
}
