/* InstallerSnap: Installer.app's screens drawn to PNG files, with its own
   controller, nothing installed. usage: InstallerSnap DIR [-NSLanguages ...] */
#import <AppKit/AppKit.h>
#import "ISController.h"
@interface ISController (Snap)
- (void)showScreen:(ISScreen)which;
@end
static void quiet(NSException *e) { NSLog(@"UNCAUGHT %@: %@", [e name], [e reason]); _exit(3); }
static void spin(double s) { [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:s]]; }
int main(int argc, const char **argv)
{
  CREATE_AUTORELEASE_POOL (pool);
  [NSApplication sharedApplication];
  NSSetUncaughtExceptionHandler(quiet);
  NSString *dir = [NSString stringWithUTF8String:argv[1]];
  ISController *c = [[ISController alloc] init];
  [NSApp setDelegate:c];
  [c applicationDidFinishLaunching:nil];
  spin(1.5);
  NSWindow *w = [c valueForKey:@"window"];
  const char *names[] = { "1-welcome", "2-disk", "3-installing", "4-failed", "5-done" };
  for (int i = 0; i <= ISScreenDone; i++)
    {
      if (i == ISScreenDone)
        [c setValue:[NSNumber numberWithDouble:432] forKey:@"installSeconds"];
      [c showScreen:(ISScreen)i];
      spin(0.5);
      NSView *v = [w contentView];
      [v display];
      NSBitmapImageRep *rep = [v bitmapImageRepForCachingDisplayInRect:[v bounds]];
      [v cacheDisplayInRect:[v bounds] toBitmapImageRep:rep];
      [[rep representationUsingType:NSPNGFileType properties:[NSDictionary dictionary]]
        writeToFile:[dir stringByAppendingPathComponent:
                       [NSString stringWithFormat:@"%s.png", names[i]]] atomically:YES];
    }
  [[c valueForKey:@"refreshTimer"] invalidate];
  _exit(0);
  RELEASE (pool);
}
