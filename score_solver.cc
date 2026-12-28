/*
 * darts - Dart game checkout solver.
 *
 * Written in 2016 by Ricardo Garcia <r@rg3.name>
 *
 * To the extent possible under law, the author(s) have dedicated all copyright
 * and related and neighboring rights to this software to the public domain
 * worldwide. This software is distributed without any warranty.
 *
 * You should have received a copy of the CC0 Public Domain Dedication along
 * with this software. If not, see
 * <http://creativecommons.org/publicdomain/zero/1.0/>.
 */
#include <algorithm>
#include <cmath>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>

#include "score_solver.h"
#include "segment.h"

using std::back_inserter;
using std::copy;
using std::lround;
using std::move;
using std::pow;
using std::reverse;
using std::string;
using std::stringstream;
using std::vector;

namespace {
    // Auxiliary methods and data types.
    template <typename T>
       string to_str(const T &a)
       {
           stringstream aux;
           aux << a;
           return aux.str();
       }

    void generate_segments(
        vector<Segment> &all_segments,
        vector<Segment> &finishers)
    {
        // Constants.
        static const int FIRST = 1;
        static const int LAST = 20;

        vector<Segment> singles;
        vector<Segment> doubles;
        vector<Segment> triples;

        // Difficulty scores are only a heuristic. They were chosen by comparing
        // the results with practical examples from published checkout charts,
        // so they reflect which segments players prefer and not only how hard
        // it is to hit them.

        // Singles are the easiest ones, but their score is not close to zero
        // because using one more dart has a cost. Make no distinctions.
        for (int i = LAST; i >= FIRST; --i)
        {
            singles.emplace_back(i, to_str(i), 30);
        }

        // Doubles are much more difficult. Make the ones players usually prefer
        // to finish on a bit easier. Missing a double often means hitting the
        // single next to it, so doubles that can be halved more times are
        // better: D16 leaves D8, then D4, D2 and D1. Missing D1 that way is
        // always a bust. The differences have to be small so D4 and D2 are not
        // chosen over D8.
        for (int i = LAST; i >= FIRST; --i)
        {
            int difficulty = 60;
            if (i == 20 || i == 16)
                difficulty = 54;
            else if (i == 18 || i == 12 || i == 10 || i == 8)
                difficulty = 57;
            else if (i == 4)
                difficulty = 58;
            else if (i == 2)
                difficulty = 59;
            doubles.emplace_back(i * 2, "D" + to_str(i), difficulty);
        }

        // Triples are about as hard to hit as doubles, but missing one usually
        // scores something. Make the highest ones a bit easier.
        for (int i = LAST; i >= FIRST; --i)
        {
            int difficulty = 50;
            if (i == 20)
                difficulty = 47;
            else if (i == 19)
                difficulty = 48;
            else if (i == 18 || i == 17)
                difficulty = 49;
            triples.emplace_back(i * 3, "T" + to_str(i), difficulty);
        }

        // The Ring is easier to hit than its score suggests, but checkout
        // charts rarely use it.
        Segment bull(50, "Bull", 90);
        Segment ring(25, "Ring", 48);

        // Finishers.
        finishers.push_back(bull);
        copy(doubles.begin(), doubles.end(), back_inserter(finishers));

        // All possible scores.
        copy(singles.begin(), singles.end(), back_inserter(all_segments));
        copy(doubles.begin(), doubles.end(), back_inserter(all_segments));
        copy(triples.begin(), triples.end(), back_inserter(all_segments));
        all_segments.push_back(bull);
        all_segments.push_back(ring);
    }
}

ScoreSolver::ScoreSolver()
{
}

vector<Segment>
ScoreSolver::solve(int score, int darts)
{
    // Data needed for a recursive call.
    vector<Segment> all_segments;
    vector<Segment> finishers;
    Solution partial;
    Solution best;

    // Generate all dartboard segments, in two groups.
    generate_segments(all_segments, finishers);

    // Find the best solution to the given score and number of darts. It will
    // be empty if the score cannot be solved.
    solve_using(score, darts, finishers, all_segments, partial, best);

    // Note the solution is reversed due to the finishing dart being first in
    // the list. Hence the need to reverse the segments before returning.
    auto ret = best.get_segments();
    reverse(ret.begin(), ret.end());
    return ret;
}

ScoreSolver::Solution::Solution()
    : difficulty(0), segments()
{
}

ScoreSolver::Solution
ScoreSolver::Solution::combine(const Segment &s)
{
    Solution ret(*this);
    ret.push(s);
    return ret;
}

void
ScoreSolver::Solution::push(const Segment &s)
{
    segments.push_back(s);
    difficulty += last_difficulty();
}

void
ScoreSolver::Solution::pop()
{
    if (empty())
        return;
    difficulty -= last_difficulty();
    segments.pop_back();
}

bool
ScoreSolver::Solution::empty() const
{
    return segments.empty();
}

bool
ScoreSolver::Solution::is_easier_than(const Solution &other) const
{
    return (difficulty < other.difficulty);
}

bool
ScoreSolver::Solution::operator<(const Solution &other) const
{
    if (difficulty != other.difficulty)
        return (difficulty < other.difficulty);

    if (segments.size() != other.segments.size())
        return (segments.size() < other.segments.size());

    // Compare darts in throwing order, which is the reverse of the storage
    // order. Different segments with the same value (e.g. 12, D6 and T4) always
    // have different difficulties, so throw the easiest one first.
    for (auto i = segments.rbegin(), j = other.segments.rbegin();
         i != segments.rend(); ++i, ++j)
    {
        const int value = i->get_value();
        const int other_value = j->get_value();

        if (value != other_value)
            return (value > other_value);
        if (i->get_difficulty() != j->get_difficulty())
            return (i->get_difficulty() < j->get_difficulty());
    }

    return false;
}

vector<Segment>
ScoreSolver::Solution::get_segments() const
{
    return segments;
}

// The difficulty of a given solution is the added difficulty score of each
// segment, but this score is slightly increased if we already have other darts
// in the segment, as hitting it again with a new dart can be more complicated.
long
ScoreSolver::Solution::last_difficulty() const
{
    // The difficulty of a given segment is multiplied by 1.05^d, where d is the
    // number of darts already in that segment. Like the difficulty scores, this
    // is a heuristic. Checkout charts repeat triples frequently, so the
    // increase has to be small.
    static const double BASE = 1.05;

    // Each addend is rounded to an integer number of thousandths. This way, the
    // total does not depend on the order of the darts due to floating point
    // rounding errors, and ties are detected reliably.
    static const double SCALE = 1000.0;

    // Segments with the same value and difficulty are the same one.
    const Segment &last = segments.back();
    int previous = 0;

    for (auto i = segments.begin(); i != segments.end() - 1; ++i)
    {
        if (i->get_value() == last.get_value() &&
            i->get_difficulty() == last.get_difficulty())
            ++previous;
    }

    return lround(last.get_difficulty() * pow(BASE, previous) * SCALE);
}

void
ScoreSolver::solve_using(int score, int darts,
                         const vector<Segment> &current_segments,
                         const vector<Segment> &next_segments,
                         Solution &partial,
                         Solution &best)
{
    // No solution.
    if (darts <= 0 || score <= 0)
        return;

    // Every dart adds some difficulty, so this can't lead to a better solution
    // unless it's still easier than the best one.
    if (!best.empty() && !partial.is_easier_than(best))
        return;

    // Try every possible segment.
    for (auto &i : current_segments)
    {
        if (i.get_value() > score)
            continue;

        // Exact match. Keep looking after finding one, because other segments
        // may have the same value and be easier.
        if (i.get_value() == score)
        {
            Solution candidate = partial.combine(i);
            if (best.empty() || candidate < best)
                best = move(candidate);
            continue;
        }

        // No darts left for the remaining score.
        if (darts == 1)
            continue;

        // Solve the remaining score with a recursive call.
        partial.push(i);
        solve_using(score - i.get_value(), darts - 1,
                    next_segments, next_segments,
                    partial, best);
        partial.pop();
    }
}
