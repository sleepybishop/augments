#!/usr/bin/env perl
use strict;
use warnings;
use Test::More tests => 6;
use File::Spec;
use File::Temp qw(tempfile);
use lib 't/util';
use TestHelper qw(run_commands);

sub run_queries {
    return run_commands(join("\n", @_) . "\n");
}

my $res1 = run_queries(
    "LCP ADD apple",
    "LCP ADD application",
    "LCP QUERY"
);
is($res1->[0], 4, "LCP of 'apple' and 'application' is 4 ('appl')");

my $res2 = run_queries(
    "LCP ADD apple",
    "LCP ADD application",
    "LCP ADD app",
    "LCP QUERY"
);
is($res2->[0], 3, "LCP drops to 3 ('app') when inserting 'app'");

my $res3 = run_queries(
    "LCP ADD apple",
    "LCP ADD application",
    "LCP ADD app",
    "LCP ADD banana",
    "LCP QUERY"
);
is($res3->[0], 0, "LCP drops to 0 when inserting 'banana'");

my $res4 = run_queries(
    "LCP ADD apple",
    "LCP ADD application",
    "LCP ADD app",
    "LCP ADD banana",
    "LCP REMOVE banana",
    "LCP QUERY"
);
is($res4->[0], 3, "LCP reverts to 3 after removing 'banana'");

SKIP: {
    skip 'Graphviz dot is unavailable', 2 unless grep { -x "$_/dot" } File::Spec->path();
    my $key = 'q' x 6000;
    my $graph = run_queries("LCP ADD $key", "LCP ADD a b", "LCP ADD a  b", "LCP GRAPH");
    my ($file, $path) = tempfile(UNLINK => 1);
    print {$file} join("\n", @$graph), "\n" or die "Could not write DOT: $!";
    close $file or die "Could not close DOT file: $!";
    open my $svg, '-|', 'dot', '-Tsvg', $path or die "Could not run dot: $!";
    my $rendered = do { local $/; <$svg> };
    ok(close($svg) && index($rendered, $key) >= 0, "Graphviz renders the complete 6000-character LCP key");
    # Graphviz may emit a nonbreaking space to preserve consecutive spaces in SVG.
    $rendered =~ s/&#160;|&#xA0;|\xC2\xA0/ /gi;
    ok(index($rendered, 'a b') >= 0 && index($rendered, 'a  b') >= 0, "rendered LCP keys preserve distinct space counts");
}
