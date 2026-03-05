#include "PluginEditor.h"

EngineDrumKitEditor::EngineDrumKitEditor (EngineDrumKitProcessor& p)
    : AudioProcessorEditor (p), processor (p)
{
    setSize (1200, 700);
    setResizable (true, true);

    // TODO: configure WebBrowserComponent with native functions for C++ <-> JS bridge
    // See architecture-spec.md for withNativeFunction() setup
    //
    // auto options = juce::WebBrowserComponent::Options()
    //     .withNativeFunction ("setParam", ...)
    //     .withNativeFunction ("setEngineType", ...)
    //     .withResourceProvider (...);
    //
    // For now, just a placeholder
    webView = std::make_unique<juce::WebBrowserComponent> ();
    addAndMakeVisible (*webView);

    // Load the webview UI
    auto resourceDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                           .getParentDirectory().getChildFile ("Resources").getChildFile ("webview");
    auto indexFile = resourceDir.getChildFile ("index.html");
    if (indexFile.existsAsFile())
        webView->goToURL (indexFile.getFullPathName());
}

EngineDrumKitEditor::~EngineDrumKitEditor() {}

void EngineDrumKitEditor::resized()
{
    if (webView)
        webView->setBounds (getLocalBounds());
}
