// Catch2 main for the plugin tests: JUCE's GUI and message thread are set up once.
#define CATCH_CONFIG_RUNNER
#include <catch_amalgamated.hpp>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

int main(int argc, char* argv[]) {
  juce::ScopedJuceInitialiser_GUI gui;
  return Catch::Session().run(argc, argv);
}
