#include "Editor.h"

StandaloneHost* standaloneHost = nullptr;

AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
