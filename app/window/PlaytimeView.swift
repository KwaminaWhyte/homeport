import SwiftUI

/// Under a game's Play button: how long it was played, in all and this week.
struct PlaytimeLine: View {
    let game: Game
    @ObservedObject var library: Library
    @ObservedObject var times: Times
    @ObservedObject var diary: Diary

    var body: some View {
        Text(words).font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
    }

    private var words: String {
        guard library.counting.contains(game.id) || times.all[game.id] != nil else { return "Made before playtime was counted. Convert it again to count it." }
        guard let time = times.all[game.id] else { return "Not played yet." }
        var text = "Played for \(Playtime.words(time.total))"
        if time.sessions > 0 { text += " in \(time.sessions) session\(time.sessions == 1 ? "" : "s")" }
        text += "."
        let week = time.week()
        if week >= 60, week < time.total - 60 { text += " This week: \(Playtime.words(week))." }
        if let last = times.last(game.id, diary) { text += " Last played \(last.formatted(.relative(presentation: .named)))." }
        return text
    }
}

/// On the Activity page: every game that was played, the most played first.
struct PlaytimePanel: View {
    @ObservedObject var chosen: Chosen
    @ObservedObject var times: Times
    @State private var all = false
    private static let few = 8

    var body: some View {
        let games = chosen.games.filter { times.all[$0.id] != nil }.sorted { times.total($0.id) > times.total($1.id) }
        if let first = games.first {
            let most = max(times.total(first.id), 1), week = games.reduce(0) { $0 + times.all[$1.id]!.week() }
            VStack(alignment: .leading, spacing: 8) {
                HStack {
                    Text("Time played").font(Look.label(13)).foregroundStyle(Look.quiet).accessibilityAddTraits(.isHeader)
                    Spacer()
                    Text(week < 60 ? "Nothing this week" : "\(Playtime.words(week)) this week").font(.system(size: 12)).foregroundStyle(Look.quiet)
                }
                .padding(.horizontal, 6)
                summary(games)
                VStack(spacing: 0) {
                    ForEach(all ? games : Array(games.prefix(Self.few))) { game in
                        Button { chosen.open(game) } label: { row(game, most) }.buttonStyle(Lift())
                    }
                }
                .padding(.vertical, 6).panel()
                if games.count > Self.few { Button(all ? "Show fewer" : "Show all \(games.count)") { withAnimation(Motion.settle) { all.toggle() } }.buttonStyle(GlassButton(height: 28)) }
                Text("Counted by the games themselves while they are in front, and kept on this Mac only. Games made by an older Homeport are not counted until you convert them again.")
                    .font(.system(size: 12)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true).padding(.leading, 6)
            }
        }
    }

    /// Totals across every game, and the last two weeks at a glance.
    private func summary(_ games: [Game]) -> some View {
        let played = Array(times.all.values)
        let total = played.reduce(0) { $0 + $1.total }
        let sessions = played.reduce(0) { $0 + $1.sessions }
        let streak = Playtime.streak(Playtime.days(played))
        let longest = games.compactMap { game -> (game: Game, span: Playtime.Span)? in
            guard let span = times.all[game.id]?.longest else { return nil }
            return (game, span)
        }.max { $0.span.to.timeIntervalSince($0.span.from) < $1.span.to.timeIntervalSince($1.span.from) }
        let recent = recentDays(), recentTotal = recent.reduce(0) { $0 + $1.seconds }
        return VStack(alignment: .leading, spacing: 10) {
            HStack(alignment: .top, spacing: 18) {
                VStack(alignment: .leading, spacing: 3) {
                    Text("Played in total").font(Look.label(12)).foregroundStyle(Look.quiet)
                    Text(Playtime.words(total)).font(Look.title(28)).monospacedDigit().lineLimit(1).minimumScaleFactor(0.65)
                    Text("\(sessions) session\(sessions == 1 ? "" : "s") in \(played.count) game\(played.count == 1 ? "" : "s")")
                        .font(.system(size: 12)).foregroundStyle(Look.quiet)
                }
                Spacer(minLength: 8)
                if recentTotal > 0 {
                    VStack(alignment: .trailing, spacing: 5) {
                        Text("Last 14 days").font(.system(size: 11, weight: .semibold)).foregroundStyle(Look.quiet)
                        MiniBars(days: recent).frame(width: 220, height: 46)
                    }
                    .accessibilityElement(children: .ignore)
                    .accessibilityLabel("Last 14 days: \(Playtime.words(recentTotal))")
                }
            }
            .padding(16).panel(16)
            HStack(spacing: 10) {
                StatTile(title: "Sessions", value: "\(sessions)")
                StatTile(title: "Days in a row", value: "\(streak)")
                if let longest {
                    StatTile(title: "Longest session", value: Playtime.words(longest.span.to.timeIntervalSince(longest.span.from), short: true), note: longest.game.title)
                }
            }
            .fixedSize(horizontal: false, vertical: true) // all as tall as the tallest
        }
    }

    private func recentDays(_ count: Int = 14) -> [(day: Date, seconds: TimeInterval)] {
        let calendar = Calendar.current, today = calendar.startOfDay(for: Date())
        return (0..<count).reversed().map { offset in
            let day = calendar.date(byAdding: .day, value: -offset, to: today) ?? today
            let end = calendar.date(byAdding: .day, value: 1, to: day) ?? day
            let seconds = times.all.values.reduce(0) { $0 + $1.within(DateInterval(start: day, end: end)) }
            return (day, seconds)
        }
    }

    private func row(_ game: Game, _ most: TimeInterval) -> some View {
        let time = times.all[game.id]!, week = time.week()
        return HStack(spacing: 14) {
            Cover(game: game, picture: chosen.library.picture(game), named: false).frame(width: 52, height: 39).clipShape(RoundedRectangle(cornerRadius: 9, style: .continuous))
            VStack(alignment: .leading, spacing: 6) {
                HStack(spacing: 10) {
                    Text(game.title).font(Look.label(14)).lineLimit(1)
                    Spacer(minLength: 8)
                    if week >= 60 { Text("\(Playtime.words(week, short: true)) this week").font(.system(size: 12)).foregroundStyle(Look.quiet) }
                    Text(Playtime.words(time.total, short: true)).font(Look.label(13).monospacedDigit())
                }
                GeometryReader { room in
                    Capsule().fill(Color.white.opacity(0.1)).overlay(alignment: .leading) {
                        Capsule().fill(game.color.blended(with: Look.cream, by: 0.25)).frame(width: max(room.size.width * time.total / most, 4))
                    }
                }
                .frame(height: 5)
            }
        }
        .padding(.horizontal, 12).padding(.vertical, 7).contentShape(Rectangle())
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(game.title), played for \(Playtime.words(time.total))\(week >= 60 ? ", \(Playtime.words(week)) of it this week" : "")")
    }
}

/// Fourteen small bars, one for each day, today on the right.
private struct MiniBars: View {
    let days: [(day: Date, seconds: TimeInterval)]

    var body: some View {
        let most = max(days.map(\.seconds).max() ?? 0, 1)
        HStack(alignment: .bottom, spacing: 3) {
            ForEach(Array(days.enumerated()), id: \.offset) { index, day in
                GeometryReader { room in
                    VStack(spacing: 0) {
                        Spacer(minLength: 0)
                        Capsule()
                            .fill(day.seconds > 0 ? (index == days.count - 1 ? Look.coral : Look.cream.opacity(0.82)) : Color.white.opacity(0.12))
                            .frame(height: max(3, room.size.height * max(day.seconds / most, 0.07)))
                    }
                }
            }
        }
    }
}

/// One number and what it means, for the time played summary.
private struct StatTile: View {
    let title: String, value: String
    var note: String? = nil

    var body: some View {
        VStack(alignment: .leading, spacing: 3) {
            Text(title).font(.system(size: 11, weight: .semibold)).tracking(0.4).foregroundStyle(Look.quiet).lineLimit(1)
            Text(value).font(Look.title(20)).monospacedDigit().lineLimit(1).minimumScaleFactor(0.7)
            if let note { Text(note).font(.system(size: 11)).foregroundStyle(Look.quiet).lineLimit(1) }
        }
        .padding(12).frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        .background(Color.white.opacity(0.05), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
        .overlay(RoundedRectangle(cornerRadius: 14, style: .continuous).strokeBorder(Look.edge))
    }
}
