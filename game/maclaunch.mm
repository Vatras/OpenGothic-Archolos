#import <AppKit/AppKit.h>

void finishMacLaunch() {
  // Tempest pumps events itself, so NSApplication.run never finishes
  // launching AppKit or starts handling accessibility and Quit requests.
  [NSApp finishLaunching];
  }
