import AppIntents
import AppKit

/// What Siri and the Shortcuts app can ask of Homeport: to open a game that was made. macOS learns of it from Metadata.appintents, which
/// app/intents.sh makes from this file.
@MainActor enum Asked {
    static var library: Library?
    static var open: (URL) async throws -> Void = { _ = try await NSWorkspace.shared.openApplication(at: $0, configuration: NSWorkspace.OpenConfiguration()) }

    static func games() -> [MadeGame] {
        let library = library ?? Library()
        library.refresh() // one may have been made or removed since
        return library.games.filter { library.apps[$0.id] != nil }.map { MadeGame(id: $0.id, title: $0.title) }
    }
    static func play(_ id: String, _ title: String) async throws {
        let library = library ?? Library()
        library.refresh()
        guard let app = library.apps[id] else { throw Gone(title: title) }
        try await open(app)
    }

    struct Gone: Error, CustomLocalizedStringResourceConvertible {
        let title: String
        var localizedStringResource: LocalizedStringResource { "\(title) is not on this Mac any more. You can add it again in Homeport." }
    }
}

struct MadeGame: AppEntity {
    static let typeDisplayRepresentation: TypeDisplayRepresentation = "Game"
    static let defaultQuery = MadeGames()
    let id: String
    let title: String // on lines of their own: Apple's tool cannot read two on one
    var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(title)") }
}

struct MadeGames: EntityStringQuery {
    @MainActor func entities(for ids: [String]) async throws -> [MadeGame] { Asked.games().filter { ids.contains($0.id) } }
    @MainActor func entities(matching text: String) async throws -> [MadeGame] { Asked.games().filter { $0.title.localizedStandardContains(text) } }
    @MainActor func suggestedEntities() async throws -> [MadeGame] { Asked.games() }
}

struct PlayGame: AppIntent {
    static let title: LocalizedStringResource = "Play a Game"
    static let description = IntentDescription("Opens a game that you added to Homeport.")
    static let openAppWhenRun = false

    @Parameter(title: "Game", requestValueDialog: "Which game?") var game: MadeGame
    static var parameterSummary: some ParameterSummary { Summary("Play \(\.$game)") }

    @MainActor func perform() async throws -> some IntentResult {
        try await Asked.play(game.id, game.title)
        return .result()
    }
}

struct HomeportShortcuts: AppShortcutsProvider {
    static var appShortcuts: [AppShortcut] {
        AppShortcut(intent: PlayGame(), phrases: ["Play \(\.$game) in \(.applicationName)", "Play a game in \(.applicationName)"], shortTitle: "Play a Game", systemImageName: "gamecontroller.fill")
    }
}
