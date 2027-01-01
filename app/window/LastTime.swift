import Combine
import Foundation

/// How a game ended last time, when it did not end well, as its own runner wrote it down: kit/src/window/last_time.c. The lines below
/// the first are those that app/reasons.py reads when an app is tried for the first time.
struct LastTime: Equatable, Sendable {
    let began: Date, ended: Date, told: String

    static func file(_ id: String, _ support: URL) -> URL { support.appendingPathComponent("\(id)/kit-last.txt") }
    static func forget(_ id: String, _ support: URL) { try? FileManager.default.removeItem(at: file(id, support)) }

    /// Nil when it ended well, still runs, or was open when the Mac was switched off.
    static func read(_ id: String, _ support: URL, boot: Date = Self.boot) -> LastTime? {
        let file = file(id, support)
        guard let data = try? Data(contentsOf: file), let changed = (try? FileManager.default.attributesOfItem(atPath: file.path))?[.modificationDate] as? Date else { return nil }
        let text = String(decoding: data, as: UTF8.self), first = text.prefix { $0 != "\n" }.split(separator: " ")
        guard first.count == 3, first[0] == "==", let process = pid_t(first[1]), let seconds = Double(first[2]), process > 0 else { return nil }
        let began = Date(timeIntervalSince1970: seconds)
        guard began > boot, kill(process, 0) != 0 else { return nil }
        return LastTime(began: began, ended: changed, told: String(text.drop { $0 != "\n" }.dropFirst()))
    }
    static var boot: Date {
        var time = timeval(), size = MemoryLayout<timeval>.size
        return sysctlbyname("kern.boottime", &time, &size, nil, 0) == 0 ? Date(timeIntervalSince1970: Double(time.tv_sec)) : .distantPast
    }

    /// One plain sentence or two. Nil when nothing says that the end was a bad one.
    var words: String? {
        if let why = last("^converted program stopped: (.+)$") { return Self.plain(why) }
        if told.contains("of this Mac's memory") { return "It was ended, because it had taken almost all of this Mac's memory." }
        let message = last("^message \"(.*?)\": (.*(?:\\n(?!converted program |message \"|\\w+: ).+)*)")
        if let code = last("^converted program ended with exit code (-?\\d+)$") {
            if let message { return "It showed the message “\(Self.short(message))” and closed." }
            if let lost = last("^converted program wrote this, where nobody reads it:\\n((?:.*\\n)*?)converted program ended") { return "It closed by itself. Its last words were “\(Self.short(lost, end: true))”." }
            // Some games always end with a number, so that alone is no fault. One that was gone at once did not play.
            return ended.timeIntervalSince(began) < 60 ? "It closed by itself soon after its start and did not say why (exit code \(code))." : nil
        }
        if told.contains("the program called abort") { return "It gave up by itself and did not say why." }
        return "It closed without a word. It crashed, or was forced to quit." + (message.map { " The last message it showed was “\(Self.short($0))”." } ?? "")
    }

    private static func plain(_ why: String) -> String {
        let text = NSRange(why.startIndex..., in: why)
        if let found = try! NSRegularExpression(pattern: "^it called (\\S+) in (\\S+) from").firstMatch(in: why, range: text), let call = Range(found.range(at: 1), in: why) {
            return "It asked Windows for something that Homeport does not have yet (\(why[call]))."
        }
        if why.contains("not converted") { return "It came to a part of its program that Homeport had not converted." }
        if why.hasPrefix("out of memory") || why.hasPrefix("no room for") { return "It needed more memory than a converted game can have." }
        if why.contains("nothing handled") || why.contains("bad pointer") { return "Something went wrong inside it, and it could not go on. The fault may be the game's or Homeport's." }
        return "It stopped: \(short(why))."
    }
    /// A game's own text can be of any length.
    private static func short(_ text: String, end: Bool = false) -> String {
        let one = text.split(whereSeparator: \.isWhitespace).joined(separator: " "), most = 220
        return one.count <= most ? one : end ? "…" + one.suffix(most) : one.prefix(most) + "…"
    }
    /// The last place where it is found. Two groups are a message's title and text.
    private func last(_ pattern: String) -> String? {
        let all = try! NSRegularExpression(pattern: pattern, options: .anchorsMatchLines).matches(in: told, range: NSRange(told.startIndex..., in: told))
        guard let found = all.last else { return nil }
        return (1..<found.numberOfRanges).compactMap { Range(found.range(at: $0), in: told).map { String(told[$0]) } }.filter { !$0.isEmpty }.joined(separator: ": ")
    }
}

/// How each game ended last time.
@MainActor final class Ends: ObservableObject {
    @Published private(set) var all: [String: LastTime] = [:]
    private let library: Library, support: URL
    private var forced: Set<String> = [] // the player ended these from here, which is no news

    init(_ library: Library) {
        self.library = library
        support = library.support
    }
    func look() async {
        let games = library.games.map(\.id), support = support
        let now = await Task.detached {
            Dictionary(uniqueKeysWithValues: games.compactMap { id in LastTime.read(id, support).flatMap { $0.words == nil ? nil : (id, $0) } })
        }.value
        for id in forced where now[id] != nil { LastTime.forget(id, support) }
        let new = now.filter { !forced.contains($0.key) }
        forced.subtract(now.keys)
        if new != all { all = new }
    }
    func force(_ id: String) { forced.insert(id) }
    func forget(_ id: String) {
        LastTime.forget(id, support)
        all[id] = nil
    }
}
