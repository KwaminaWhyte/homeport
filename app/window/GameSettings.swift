import Foundation

/// The player's settings for one game, in the file that the game itself reads: see kit/src/window/settings.c.
struct GameSettings: Equatable {
    struct Change: Equatable, Identifiable {
        var id = UUID()
        var from: String
        var to: String
        static func == (a: Self, b: Self) -> Bool { a.from == b.from && a.to == b.to }
    }
    var full = false, smooth = false, volume = 100, keys: [Change] = [], pads: [Change] = []

    /// A controller for a game that only knows the keyboard. The sticks' names have the direction at the end.
    static let controller = [("dpup", "Up"), ("dpdown", "Down"), ("dpleft", "Left"), ("dpright", "Right"), ("lefty-", "Up"), ("lefty+", "Down"), ("leftx-", "Left"),
                             ("leftx+", "Right"), ("a", "Space"), ("b", "Escape"), ("x", "Z"), ("y", "X"), ("start", "Return")].map { Change(from: $0.0, to: $0.1) }
    static let wasd = [("W", "Up"), ("A", "Left"), ("S", "Down"), ("D", "Right")]
    /// For a keyboard without a number pad: the same cross, under the right hand.
    static let pad = [("I", "Keypad 8"), ("J", "Keypad 4"), ("K", "Keypad 2"), ("L", "Keypad 6")]
    static let partNames = ["dpup": "D-pad up", "dpdown": "D-pad down", "dpleft": "D-pad left", "dpright": "D-pad right", "lefty-": "Left stick up", "lefty+": "Left stick down",
                            "leftx-": "Left stick left", "leftx+": "Left stick right", "a": "A or Cross", "b": "B or Circle", "x": "X or Square", "y": "Y or Triangle", "start": "Start or Menu",
                            "back": "Back or View", "leftshoulder": "Left shoulder", "rightshoulder": "Right shoulder", "lefttrigger+": "Left trigger", "righttrigger+": "Right trigger"]

    init() {}
    init(_ text: String) {
        for line in text.split(separator: "\n") {
            let part = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard part.count >= 2 else { continue }
            switch part[0] {
            case "screen": full = part[1] == "full"
            case "smooth": smooth = part[1] == "1"
            case "volume": volume = min(max(Int(part[1]) ?? 100, 0), 100)
            case "key" where part.count > 2: keys.append(Change(from: part[1], to: part[2]))
            case "pad" where part.count > 2: pads.append(Change(from: part[1], to: part[2]))
            default: break
            }
        }
    }
    var text: String {
        (["screen\t\(full ? "full" : "window")", "smooth\t\(smooth ? 1 : 0)", "volume\t\(volume)"]
            + keys.filter { !$0.from.isEmpty && !$0.to.isEmpty }.map { "key\t\($0.from)\t\($0.to)" } + pads.map { "pad\t\($0.from)\t\($0.to)" }).joined(separator: "\n") + "\n"
    }

    static func file(_ id: String, _ support: URL) -> URL { support.appendingPathComponent("\(id)/kit-settings.txt") }
    static func read(_ id: String, _ support: URL) -> GameSettings { (try? String(contentsOf: file(id, support), encoding: .utf8)).map(GameSettings.init) ?? GameSettings() }
    func write(_ id: String, _ support: URL) throws {
        let file = Self.file(id, support)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try Data(text.utf8).write(to: file, options: .atomic)
    }
}
