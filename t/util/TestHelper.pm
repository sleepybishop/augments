package TestHelper;
use strict;
use warnings;
use Exporter 'import';
use IPC::Open2 qw(open2);

our @EXPORT_OK = qw(run_commands);

sub run_commands {
    my ($commands) = @_;
    # An anonymous file keeps parallel captures private without using Perl's
    # rand() stream, which the fuzz tests seed to reproduce their commands.
    open my $output, '+>', undef or die "Could not open temporary test output: $!";
    my $pid = open2('>&' . fileno($output), my $input,
                    'valgrind', '--leak-check=full', '--error-exitcode=1', './t/util/test_helper');
    print {$input} $commands or die "Could not write commands: $!";
    close $input or die "Could not close test_helper input: $!";
    waitpid($pid, 0) == $pid or die "Could not wait for test_helper: $!";
    die "test_helper/valgrind failed with status $?" if $? != 0;

    seek($output, 0, 0) or die "Could not rewind test_helper output: $!";
    my @lines = <$output>;
    chomp @lines;
    return \@lines;
}

1;
