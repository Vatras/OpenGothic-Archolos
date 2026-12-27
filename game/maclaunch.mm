#import <AppKit/AppKit.h>
#include <Tempest/Application>

int runMacApplication() {
  // Tempest pumps events without NSApplication.run. Finish launching AppKit
  // and give each iteration its own pool just as AppKit would.
  @autoreleasepool {
    [NSApp finishLaunching];
    }
  while(Tempest::Application::isRunning()) {
    @autoreleasepool {
      Tempest::Application::processEvents();
      }
    }
  return 0;
  }
