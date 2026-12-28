import Foundation

/// One time that a game showed nothing and asked for nothing for ten seconds, as it wrote down itself: see kit/src/window/quiet.c.
/// Most are long loads, so it is never called a fault here.
struct Freeze: Identifiable, Equatable, Sendable {
    let game: String, date: Date, waited: Int
    var over: Int?      // seconds until it went on by itself; none: it had not when the log ends
    var text: String
    var id: String { "\(game) \(date.timeIntervalSinceReferenceDate)" }

    func words(_ running: Bool) -> String {
        if let over { return "Took \(over) seconds without an answer, then went on. It was probably loading." }
        return running ? "Has not answered for a while. It may still be loading." : "Did not answer for \(waited) seconds or more, and closed before it went on."
    }

    static func file(_ id: String, _ support: URL) -> URL { support.appendingPathComponent("\(id)/kit-log.txt") }

    /// Entries begin with "== <date> <time> <news> <n> seconds".
    static func read(_ log: String, _ game: String) -> [Freeze] {
        let dates = DateFormatter()
        dates.locale = Locale(identifier: "en_US_POSIX")
        dates.dateFormat = "yyyy-MM-dd HH:mm:ss"
        var found: [Freeze] = []
        for line in log.split(separator: "\n", omittingEmptySubsequences: false) {
            let part = line.split(separator: " ")
            if part.count > 5, part[0] == "==", let date = dates.date(from: "\(part[1]) \(part[2])"), let seconds = Int(part[part.count - 2]) {
                let news = part[3..<(part.count - 2)].joined(separator: " ")
                if news == "answers again after" {
                    if let last = found.indices.last, found[last].over == nil { found[last].over = seconds; found[last].text += "\n\(line)" }
                } else if news == "no answer for" { found.append(Freeze(game: game, date: date, waited: seconds, over: nil, text: String(line))) }
            } else if let last = found.indices.last, !line.isEmpty { found[last].text += "\n\(line)" }
        }
        return found
    }

    /// The newest first.
    static func all(_ games: [String], _ support: URL) -> [Freeze] {
        Array(games.flatMap { id in (try? String(contentsOf: file(id, support), encoding: .utf8)).map { read($0, id) } ?? [] }.sorted { $0.date > $1.date }.prefix(20))
    }
    static func forget(_ game: String, _ support: URL) { try? FileManager.default.removeItem(at: file(game, support)) }
}
