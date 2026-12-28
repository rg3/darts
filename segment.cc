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
#include "segment.h"

Segment::Segment(int v, const std::string &n, int d)
    : value(v), difficulty(d), name(n)
{
}

std::string
Segment::get_name() const
{
    return name;
}

int
Segment::get_difficulty() const
{
    return difficulty;
}

int
Segment::get_value() const
{
    return value;
}
