use strict;
use warnings;

use File::Temp;
use Test::More;
use Text::VCardFast;

# Options the caller gets wrong must not crash the process.  Each is run
# in a child perl, so a crash shows up as a failed test, not a dead run.

my $card = "BEGIN:VCARD\nN:a;b\nEND:VCARD\n";

my %opts = (
  'multival not a ref'    => 'multival => 1',
  'multival sparse array' => 'multival => do { my @a; $a[2] = "n"; \@a }',
  'multival hash ref'     => 'multival => {}',
  'multiparam not a ref'  => 'multiparam => "type"',
  'multiparam sparse'     => 'multiparam => [undef, "type"]',
);

for my $name (sort keys %opts) {
  my $code = "use Text::VCardFast; "
           . "Text::VCardFast::vcard2hash(qq{$card}, $opts{$name}); exit 0";
  # (a file, not -e: Windows would split the code at its quotes)
  my $script = File::Temp->new;
  print $script $code;
  close $script;
  system($^X, (map { "-I$_" } @INC), $script->filename);
  is($?, 0, "$name: no crash");
}

# a sparse list still uses the entries that are there
my @multival;
$multival[2] = 'n';
my $hash = Text::VCardFast::vcard2hash($card, multival => \@multival);
is_deeply($hash->{objects}[0]{properties}{n}[0]{values}, ['a', 'b'], 'sparse multival still applies');

# An option can be an object whose truth is worked out by Perl code: the
# input is read after that has run, so code that changes it is safe.
{
  package ChangesInput;
  our $Input;
  use overload bool => sub { $Input = "BEGIN:B\rEND:B\r" . ("\r" x 100_000); 1 }, fallback => 1;
}
for my $opt (qw(only_one barekeys)) {
  # (lines ending in CR, built up in place: otherwise perl shares the
  # buffer, which keeps the old one alive)
  $ChangesInput::Input = '';
  $ChangesInput::Input .= "BEGIN:A\rX:" . ("x" x 5000);
  $ChangesInput::Input .= "\rEND:A\r";
  my $got = eval { Text::VCardFast::vcard2hash($ChangesInput::Input, $opt => bless({}, 'ChangesInput')) };
  is($got && $got->{objects}[0]{type}, 'b', "$opt changes the input: the new input is read") or diag $@;
}

done_testing;
