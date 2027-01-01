import Combine
import Foundation

/// How long one game was played, from the spans that the game itself writes: kit/src/window/played.c. Nothing of it leaves this Mac.
struct Playtime: Equatable, Sendable {
    struct Span: Equatable, Sendable { var from: Date, to: Date }
    private(set) var spans: [Span] // in order, and none lies over another: several programs of one game may play at a time

    static func file(_ id: String, _ support: URL) -> URL { support.appendingPathComponent("\(id)/kit-played.txt") }
    static func read(_ id: String, _ support: URL) -> Playtime { Playtime((try? String(contentsOf: file(id, support), encoding: .utf8)) ?? "") }

    /// Lines of "<from> <to>", in seconds since 1970. One that was cut or makes no sense is left out.
    init(_ text: String, now: Date = Date()) {
        let all = text.split(separator: "\n").compactMap { line -> Span? in
            let part = line.split(separator: " ")
            guard part.count == 2, let from = Int(part[0]), let to = Int(part[1]), from > 1_000_000_000, from <= to, Double(to) < now.timeIntervalSince1970 + 86400 else { return nil }
            return Span(from: Date(timeIntervalSince1970: Double(from)), to: Date(timeIntervalSince1970: Double(to)))
        }.sorted { $0.from < $1.from }
        spans = []
        for one in all {
            if let last = spans.last, one.from <= last.to { spans[spans.count - 1].to = max(last.to, one.to) } else { spans.append(one) }
        }
    }

    var last: Date? { spans.last?.to }
    var total: TimeInterval { spans.reduce(0) { $0 + $1.to.timeIntervalSince($1.from) } }
    /// A play that began and ended in the same second is no session.
    var sessions: Int { spans.filter { $0.to > $0.from }.count }
    var longest: Span? { spans.filter { $0.to > $0.from }.max { $0.to.timeIntervalSince($0.from) < $1.to.timeIntervalSince($1.from) } }
    /// The days on which there was any play, counting a play over midnight on both days.
    func days(_ calendar: Calendar = .current) -> Set<Date> {
        var out = Set<Date>()
        for span in spans where span.to > span.from {
            var day = calendar.startOfDay(for: span.from)
            while day < span.to {
                out.insert(day)
                guard let next = calendar.date(byAdding: .day, value: 1, to: day) else { break }
                day = next
            }
        }
        return out
    }
    static func days(_ all: [Playtime], _ calendar: Calendar = .current) -> Set<Date> {
        all.reduce(into: Set<Date>()) { $0.formUnion($1.days(calendar)) }
    }
    /// Consecutive days with play, ending today or yesterday (a streak stays alive until today ends).
    static func streak(_ days: Set<Date>, now: Date = Date(), _ calendar: Calendar = .current) -> Int {
        let today = calendar.startOfDay(for: now)
        var day = today
        if !days.contains(day) {
            guard let yesterday = calendar.date(byAdding: .day, value: -1, to: today), days.contains(yesterday) else { return 0 }
            day = yesterday
        }
        var count = 0
        while days.contains(day) {
            count += 1
            guard let back = calendar.date(byAdding: .day, value: -1, to: day) else { break }
            day = back
        }
        return count
    }
    func within(_ time: DateInterval) -> TimeInterval {
        spans.reduce(0) { $0 + max(0, min($1.to, time.end).timeIntervalSince(max($1.from, time.start))) }
    }
    func week(_ now: Date = Date(), _ calendar: Calendar = .current) -> TimeInterval { calendar.dateInterval(of: .weekOfYear, for: now).map(within) ?? 0 }

    /// "2 hours, 5 minutes"
    static func words(_ time: TimeInterval, short: Bool = false) -> String {
        guard time >= 60 else { return short ? "< 1 min" : "less than a minute" }
        let minutes = Int(time / 60), many = { (n: Int, what: String) in "\(n) \(what)\(n == 1 ? "" : "s")" }
        if short { return minutes < 60 ? "\(minutes) min" : minutes % 60 == 0 || minutes >= 6000 ? "\(minutes / 60) h" : "\(minutes / 60) h \(minutes % 60) min" }
        return minutes < 60 ? many(minutes, "minute") : minutes % 60 == 0 || minutes >= 6000 ? many(minutes / 60, "hour") : "\(many(minutes / 60, "hour")), \(many(minutes % 60, "minute"))"
    }
}

/// The playtime of all games.
@MainActor final class Times: ObservableObject {
    @Published private(set) var all: [String: Playtime] = [:] // only games that were played
    private let library: Library, support: URL

    init(_ library: Library) {
        self.library = library
        support = library.support
        all = Self.read(library.games.map(\.id), support) // small files, and the library is in order from the start
    }
    nonisolated private static func read(_ games: [String], _ support: URL) -> [String: Playtime] {
        Dictionary(uniqueKeysWithValues: games.map { ($0, Playtime.read($0, support)) }.filter { !$0.1.spans.isEmpty })
    }
    func look() async {
        let games = library.games.map(\.id), support = support
        let now = await Task.detached { Self.read(games, support) }.value
        if now != all { all = now }
    }
    /// The later of what the game wrote and what Homeport saw.
    func last(_ id: String, _ diary: Diary) -> Date? { [all[id]?.last, diary.played[id]].compactMap { $0 }.max() }
    /// The games that can be played, the last played first. Never played ones are left out.
    func recent(_ library: Library, _ diary: Diary, most: Int = 8) -> [Game] {
        let when = library.games.compactMap { game in library.apps[game.id] == nil ? nil : last(game.id, diary).map { (game, $0) } }
        return when.sorted { $0.1 > $1.1 }.prefix(most).map(\.0)
    }
    func total(_ id: String) -> TimeInterval { all[id]?.total ?? 0 }
}
