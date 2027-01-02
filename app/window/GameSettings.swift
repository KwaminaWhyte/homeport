import Foundation

/// The player's settings for one game, in the file that the game itself reads: see kit/src/window/settings.c.
struct GameSettings: Equatable {
    struct Change: Equatable, Identifiable {
        var id = UUID()
        var from: String
        var to: String
        static func == (a: Self, b: Self) -> Bool { a.from == b.from && a.to == b.to }
    }
    /// What lies over the game: nothing, the pictures a second, or a panel with more numbers.
    enum Rate: Int { case off, number, panel }
    var full = false, smooth = false, awake = true, rate = Rate.off, network = true, sharp = true, limit: Int?, volume = 100, keys: [Change] = [], pads: [Change] = []
    private(set) var others: [String] = [] // lines of a newer Homeport, or written by hand: they stay as they are, in their order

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
        for line in text.split(separator: "\n", omittingEmptySubsequences: false).dropLast(text.hasSuffix("\n") || text.isEmpty ? 1 : 0) {
            let part = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard part.count >= 2 else { others.append(String(line)); continue }
            switch part[0] {
            case "screen": full = part[1] == "full"
            case "smooth": smooth = part[1] == "1"
            case "awake": awake = part[1] != "0"
            case "rate": rate = Int(part[1]).flatMap(Rate.init) ?? .off
            case "network": network = part[1] != "0"
            case "sharp": sharp = part[1] != "0"
            case "limit": limit = FrameLimit.read(part[1]) // the last one counts, and one that is no number is none
            case "volume": volume = min(max(Int(part[1]) ?? 100, 0), 100)
            case "key" where part.count > 2: keys.append(Change(from: part[1], to: part[2]))
            case "pad" where part.count > 2: pads.append(Change(from: part[1], to: part[2]))
            default: others.append(String(line))
            }
        }
    }
    /// As at first, but for the lines that are not Homeport's to change.
    var reset: GameSettings {
        var usual = GameSettings()
        usual.others = others
        return usual
    }
    var text: String {
        (["screen\t\(full ? "full" : "window")", "smooth\t\(smooth ? 1 : 0)", "volume\t\(volume)", "awake\t\(awake ? 1 : 0)", "rate\t\(rate.rawValue)"] + (limit.map { ["limit\t\($0)"] } ?? []) + (network ? [] : ["network\t0"]) + (sharp ? [] : ["sharp\t0"])
            + keys.filter { !$0.from.isEmpty && !$0.to.isEmpty }.map { "key\t\($0.from)\t\($0.to)" } + pads.map { "pad\t\($0.from)\t\($0.to)" } + others).joined(separator: "\n") + "\n"
    }

    static func file(_ id: String, _ support: URL) -> URL { support.appendingPathComponent("\(id)/kit-settings.txt") }
    static func read(_ id: String, _ support: URL) -> GameSettings { (try? String(contentsOf: file(id, support), encoding: .utf8)).map(GameSettings.init) ?? GameSettings() }
    func write(_ id: String, _ support: URL) throws {
        let file = Self.file(id, support)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try Data(text.utf8).write(to: file, options: .atomic)
    }
}

/// At most so many pictures a second. The kit shows each for a whole number of the display's refreshes, so that they come evenly.
enum FrameLimit {
    static let range = 10...1000

    static func read(_ text: String) -> Int? { Int(text).flatMap { range.contains($0) ? $0 : nil } }
    /// A display of 59.94 may say 59, and counts as 60.
    static func rate(_ display: Int) -> Int { display < 1 ? 60 : (display + 1) % 12 == 0 ? display + 1 : display }
    /// How many there will be.
    static func shown(_ limit: Int, _ display: Int) -> Int {
        let rate = rate(display), each = max(1, (rate + limit - 1) / limit)
        return Int((Double(rate) / Double(each)).rounded())
    }
    /// The display's rate by 2, 3, 4 and so on, down to 24, where that is a whole number.
    static func offered(_ display: Int) -> [Int] {
        let rate = rate(display)
        return rate < 48 ? [] : (2...rate / 24).filter { rate % $0 == 0 }.map { rate / $0 }
    }
}
