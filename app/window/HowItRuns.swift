import Foundation

/// A person's answer to "How does it run?", as a filled-in form on GitHub. Homeport opens it in the browser and sends nothing:
/// the person reads it there and submits it. The ids are those of .github/ISSUE_TEMPLATE/how-it-runs.yml.
struct HowItRuns: Equatable {
    enum Rating: String, CaseIterable, Identifiable {
        case well = "Runs well", problems = "Playable with problems", starts = "Starts but not playable", no = "Does not start"
        var id: String { rawValue }
        var symbol: String { ["Runs well": "checkmark.circle.fill", "Playable with problems": "circle.lefthalf.filled", "Starts but not playable": "exclamationmark.circle.fill"][rawValue] ?? "xmark.circle.fill" }
        var more: String {
            switch self {
            case .well: "You can play it as it was meant"
            case .problems: "Something is wrong, but you can play"
            case .starts: "You see something, then it goes wrong"
            case .no: "Nothing comes up, or it closes at once"
            }
        }
    }
    struct Field: Identifiable, Equatable { let id: String, name: String, value: String }

    static let form = "https://github.com/KwaminaWhyte/homeport/issues/new", mostNote = 1000
    var rating: Rating?, note = ""
    let game: String, exe: String, chip: String, memory: String, macos: String, homeport: String

    init(_ game: Game, chip: String = MacCheck.chip, memory: UInt64 = ProcessInfo.processInfo.physicalMemory, system: OperatingSystemVersion = ProcessInfo.processInfo.operatingSystemVersion,
         homeport: String = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "") {
        self.game = game.title
        exe = String((game.program.sha256 ?? "").prefix(16)) // enough to tell versions of a game apart
        self.chip = chip
        self.memory = "\(memory >> 30) GB"
        macos = "\(system.majorVersion).\(system.minorVersion)"
        self.homeport = homeport
    }

    /// Everything the form will hold.
    var fields: [Field] {
        [Field(id: "game", name: "Game", value: game), Field(id: "rating", name: "Rating", value: rating?.rawValue ?? ""), Field(id: "exe", name: "Program", value: exe), Field(id: "chip", name: "Chip", value: chip),
         Field(id: "memory", name: "Memory", value: memory), Field(id: "macos", name: "macOS", value: macos), Field(id: "homeport", name: "Homeport", value: homeport), Field(id: "note", name: "Note", value: Self.clean(note))]
    }

    /// Without the places of files, which often have a person's name in them.
    static func clean(_ note: String) -> String {
        var text = note
        let name = #"[^\s/\\"',;]+(?: [^\s/\\"',;]+){0,3}"# // a folder's name may have spaces
        for place in [#"(?i)file://\S+"#, #"(?i)\b[a-z]:\\(?:"# + name + #"\\)*[^\s"',;)]*"#, #"(?:~|/(?:Users|Volumes|private|var|tmp|home|Applications|Library|opt))/(?:"# + name + #"/)*[^\s"',;)]*"#] {
            text = text.replacingOccurrences(of: place, with: "(a file)", options: .regularExpression)
        }
        text = text.trimmingCharacters(in: .whitespacesAndNewlines)
        return text.count > mostNote ? String(text.prefix(mostNote)) : text
    }

    var url: URL? {
        guard rating != nil else { return nil }
        let plain = CharacterSet(charactersIn: "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~")
        let parts = [("template", "how-it-runs.yml"), ("title", "How it runs: \(game)")] + fields.map { ($0.id, $0.value) }
        return URL(string: Self.form + "?" + parts.filter { !$0.1.isEmpty }.map { "\($0.0)=\($0.1.addingPercentEncoding(withAllowedCharacters: plain) ?? "")" }.joined(separator: "&"))
    }
}
