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
#include <map>
#include <sstream>
#include <string>

#include "score_solver.h"
#include "segment.h"

using std::back_inserter;
using std::copy;
using std::find;
using std::lround;
using std::map;
using std::pow;
using std::reverse;
using std::string;
using std::stringstream;
using std::vector;

namespace {
    // Auxiliar methods and data types.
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

        // Single value segments are the easiest ones. Make no distinctions.
        for (int i = LAST; i >= FIRST; --i)
        {
            singles.emplace_back(i, to_str(i), 1);
        }

        // Doubles are next, but they all are much more difficult.
        // Make frequent ones a bit easier.
        doubles.emplace_back(LAST * 2, "D" + to_str(LAST), 50);
        doubles.emplace_back((LAST - 1) * 2,"D" + to_str(LAST - 1), 50);
        for (int i = LAST - 2; i >= FIRST; --i)
        {
            string aux = to_str(i);
            doubles.emplace_back(i * 2, "D" + aux, 51);
        }

        // Triples are next, together with the Ring and the Bull.
        //
        // Make frequent ones easier. Difficulty scores are somewhat arbitrary
        // for this section, but they seem to work well.
        triples.emplace_back(LAST * 3, "T" + to_str(LAST), 100);
        triples.emplace_back((LAST - 1) * 3, "T" + to_str(LAST - 1), 100);
        for (int i = LAST - 2; i >= FIRST; --i)
        {
            string aux = to_str(i);
            triples.emplace_back(i * 3, "T" + aux, 101);
        }
        Segment bull(50, "Bull", 102);
        Segment ring(25, "Ring", 103);

        // Finishers.
        finishers.push_back(bull);
        copy(doubles.begin(), doubles.end(), back_inserter(finishers));

        // All posible scores.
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
    //recalculate_difficulty();
}

ScoreSolver::Solution::Solution(const Solution &other)
    : difficulty(other.difficulty), segments(other.segments)
{
}

ScoreSolver::Solution::Solution(Solution &&other)
    : Solution()
{
    swap(other);
}

ScoreSolver::Solution::~Solution()
{
}

void
ScoreSolver::Solution::swap(Solution &other)
{
    std::swap(difficulty, other.difficulty);
    segments.swap(other.segments);
}

const ScoreSolver::Solution &
ScoreSolver::Solution::operator=(Solution other)
{
    swap(other);
    return (*this);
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
    recalculate_difficulty();
}

void
ScoreSolver::Solution::pop()
{
    if (empty())
        return;
    segments.pop_back();
    recalculate_difficulty();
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
        const int value = *i;
        const int other_value = *j;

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
// segment, but this score can be increased moderately if we already have
// other darts in the segment, as hitting it again with a new dart can be more
// complicated.
void ScoreSolver::Solution::recalculate_difficulty()
{
    static const double BASE = 1.2;

    // Each addend is rounded to an integer number of thousandths. This way, the
    // total does not depend on the order of the darts due to floating point
    // rounding errors, and ties are detected reliably.
    static const double SCALE = 1000.0;

    map<string, int> counters;
    long total = 0;
    int c;

    for (auto &i : segments)
    {
        string name = i.get_name();
        if (counters.count(name) == 0)
            c = 0;
        else
            c = counters[name];

        // The difficulty of a given segment is multiplied by 1.2^d, where
        // d is the number of darts already in that segment. This formula
        // helps prioritize plays that don't repeat segments and works well
        // with the difficulty scores we have chosen.
        total += lround(i.get_difficulty() * pow(BASE, c) * SCALE);
        counters[name] = c + 1;
    }

    difficulty = total;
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

    // Base case: last dart. Find out if a segment matches the required score.
    if (darts == 1)
    {
        auto i = find(current_segments.begin(), current_segments.end(), score);
        if (i == current_segments.end())
            return;

        Solution candidate = partial.combine(*i);
        if (best.empty() || candidate < best)
            best.swap(candidate);
        return;
    }

    // Recursive case: try every possible segment.
    for (auto &i : current_segments)
    {
        if (i > score)
            continue;

        // Exact match.
        if (i == score)
        {
            Solution candidate = partial.combine(i);
            if (best.empty() || candidate < best)
                best.swap(candidate);
        }

        // Try one segment with a recursive call.
        partial.push(i);
        solve_using(score - i, darts - 1,
                    next_segments, next_segments,
                    partial, best);
        partial.pop();
    }
}
