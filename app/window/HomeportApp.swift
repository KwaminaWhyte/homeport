import Combine
import SwiftUI

/// Homeport's window, or with --check-mac only a few lines in the terminal.
@main enum Start {
    @MainActor static func main() {
        if CommandLine.arguments.contains("--check-mac") { MacCheck.command(CommandLine.arguments) }
        HomeportApp.main()
    }
}

struct HomeportApp: App {
    @NSApplicationDelegateAdaptor(Delegate.self) private var delegate
    @AppStorage(RecentMenu.key) private var menuBar = false

    var body: some Scene {
        Window("Homeport", id: "main") {
            MainView(library: delegate.library, maker: delegate.maker, chosen: delegate.chosen)
                .frame(minWidth: 1000, minHeight: 660)
        }
        .windowStyle(.hiddenTitleBar)
        .defaultSize(width: 1180, height: 780)
        .commands { GameCommands(library: delegate.library, maker: delegate.maker, chosen: delegate.chosen) }
        Settings { Preferences(library: delegate.library, chosen: delegate.chosen) }
        MenuBarExtra("Homeport", systemImage: "gamecontroller.fill", isInserted: $menuBar) { RecentMenuItem(library: delegate.library, chosen: delegate.chosen) }
    }
}

/// Everything the window can do, for the keyboard.
struct GameCommands: Commands {
    let library: Library, maker: Maker, chosen: Chosen

    var body: some Commands {
        CommandGroup(replacing: .newItem) {
            Button("Add a Game…") { chosen.choose() }.keyboardShortcut("o")
            Button("Check a Game…") { chosen.chooseCheck() }.keyboardShortcut("o", modifiers: [.command, .shift])
        }
        CommandGroup(replacing: .undoRedo) {
            UndoCommand(chosen: chosen)
        }
        CommandGroup(before: .toolbar) {
            Button("Library") { chosen.go(.library) }.keyboardShortcut("1")
            Button("Check a Game") { chosen.go(.check) }.keyboardShortcut("2")
            Button("Activity") { chosen.go(.activity) }.keyboardShortcut("3")
            Divider()
        }
        CommandGroup(replacing: .help) {
            Button("Check My Mac") { chosen.go(.mac) }
            Button("What Homeport Cannot Do") { chosen.go(.limits) }
        }
        CommandMenu("Game") {
            CurrentGame(library: library, maker: maker, chosen: chosen)
        }
    }
}

// Views of their own, because only views in a menu are kept up to date.
private struct UndoCommand: View {
    @ObservedObject var chosen: Chosen
    var body: some View { Button("Undo Remove") { chosen.putBack() }.keyboardShortcut("z").disabled(chosen.removed == nil) }
}
private struct CurrentGame: View {
    @ObservedObject var library: Library
    @ObservedObject var maker: Maker
    @ObservedObject var chosen: Chosen
    var body: some View {
        if let game = chosen.game { GameActions(game: game, library: library, maker: maker, chosen: chosen, shortcuts: true) }
        Divider()
        Button("Next Game") { chosen.go(.game); chosen.step(1) }.keyboardShortcut(.rightArrow).disabled(!chosen.hasNext)
        Button("Previous Game") { chosen.go(.game); chosen.step(-1) }.keyboardShortcut(.leftArrow).disabled(!chosen.hasPrevious)
    }
}

@MainActor final class Delegate: NSObject, NSApplicationDelegate {
    let library: Library, maker: Maker, chosen: Chosen
    private var asking: AnyCancellable?

    override init() {
        library = Library()
        Asked.library = library
        maker = Maker(library)
        chosen = Chosen(library, maker, Works(library, maker, Diary(library.own)))
    }

    /// Files dropped on the app's icon.
    func application(_ application: NSApplication, open urls: [URL]) { if let copy = urls.first { chosen.add(copy) } }
    func applicationDidBecomeActive(_ notification: Notification) { library.refresh(); Task { await chosen.times.look(); await chosen.ends.look() } }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { !UserDefaults.standard.bool(forKey: RecentMenu.key) } // its menu is still there
    func applicationDidFinishLaunching(_ notification: Notification) {
        chosen.keeper.catchUp()
        // Siri knows the games by name, so it is told when there is another.
        asking = library.$apps.map { Set($0.keys) }.removeDuplicates().receive(on: RunLoop.main).sink { _ in HomeportShortcuts.updateAppShortcutParameters() }
    }
    func applicationWillTerminate(_ notification: Notification) { maker.stop() }
}
