import Foundation

/// A program that a game has beside itself for the player, such as its own settings. app/more_programs.py puts them into the app, and
/// the game's Info.plist names them.
struct SetUp: Identifiable, Hashable {
    let title: String, program: URL
    var id: URL { program }

    static func of(_ app: URL?) -> [SetUp] {
        guard let app, let info = NSDictionary(contentsOf: app.appendingPathComponent("Contents/Info.plist")),
              let entries = info["HomeportSetUp"] as? [[String: String]] else { return [] }
        return entries.compactMap { entry in
            guard let title = entry["title"], let runner = entry["runner"], !runner.isEmpty, !runner.contains("/") else { return nil }
            let program = app.appendingPathComponent("Contents/MacOS").appendingPathComponent(runner)
            return FileManager.default.isExecutableFile(atPath: program.path) ? SetUp(title: title, program: program) : nil
        }
    }

    /// It goes on when Homeport is closed, as the game does.
    func start() throws {
        let process = Process(), own = ProcessInfo.processInfo.environment
        process.executableURL = program
        process.environment = own.filter { ["HOME", "PATH", "TMPDIR", "USER", "LANG"].contains($0.key) }
        process.standardOutput = FileHandle.nullDevice
        process.standardError = FileHandle.nullDevice
        try process.run()
    }
}
