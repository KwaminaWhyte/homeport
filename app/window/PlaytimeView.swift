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
        var text = "Played for \(Playtime.words(time.total))."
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
