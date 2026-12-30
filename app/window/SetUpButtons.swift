import SwiftUI

/// The buttons for a game's own setup programs. The game and its setup write the same files, so only one of them is started from here.
struct SetUpButtons: View {
    let game: Game
    let app: URL?
    @ObservedObject var chosen: Chosen

    var body: some View {
        ForEach(SetUp.of(app)) { one in
            Button(one.title) {
                do { try one.start() } catch { chosen.problem = error.localizedDescription }
            }
            .disabled(chosen.running.contains(game.id) || chosen.opening == game.id || chosen.maker.working == game.id)
        }
    }
}
