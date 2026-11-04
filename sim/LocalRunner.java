import com.codingame.gameengine.runner.MultiplayerGameRunner;
import com.codingame.gameengine.runner.simulate.GameResult;

import java.util.List;

/**
 * Joue des parties locales avec l'arbitre officiel, sans viewer.
 * Arguments : league seed cmd0 cmd1
 * Affiche une ligne par partie : "RESULT seed score0 score1 turns"
 */
public class LocalRunner {
    public static void main(String[] args) {
        int league = Integer.parseInt(args[0]);
        long seed = Long.parseLong(args[1]);
        MultiplayerGameRunner runner = new MultiplayerGameRunner();
        runner.setSeed(seed);
        runner.setLeagueLevel(league);
        runner.addAgent(args[2], "p0");
        runner.addAgent(args[3], "p1");
        GameResult r = runner.simulate();
        List<String> sum = r.summaries;
        int turns = sum == null ? 0 : sum.size();
        System.out.println("RESULT " + seed + " " + r.scores.get(0) + " " + r.scores.get(1) + " " + turns);
        System.exit(0);
    }
}
