/* LWSnap: loginwindow's panel drawn to PNG (normal, and with Restart and
   Shut Down armed), using its own view code. usage: LWSnap DIR [-NSLanguages ...] */
#import <AppKit/AppKit.h>
#import "LWLoginView.h"
#include <fontconfig/fontconfig.h>
static void quiet(NSException *e) { NSLog(@"UNCAUGHT %@: %@", [e name], [e reason]); _exit(3); }
static void spin(double s) { [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:s]]; }
static void save(NSView *v, NSString *path)
{
  [v display];
  NSBitmapImageRep *rep = [v bitmapImageRepForCachingDisplayInRect:[v bounds]];
  [v cacheDisplayInRect:[v bounds] toBitmapImageRep:rep];
  [[rep representationUsingType:NSPNGFileType properties:[NSDictionary dictionary]] writeToFile:path atomically:YES];
}
int main(int argc, const char **argv)
{
  CREATE_AUTORELEASE_POOL (pool);
  FcConfigAppFontAddDir(NULL, (const FcChar8 *)[[[NSBundle mainBundle] pathForResource:@"Fonts" ofType:nil] fileSystemRepresentation]);
  [NSApplication sharedApplication];
  NSSetUncaughtExceptionHandler(quiet);
  NSString *dir = [NSString stringWithUTF8String:argv[1]];
  NSRect fr = NSMakeRect(0, 0, LW_PANEL_WIDTH + 2, LW_PANEL_HEIGHT + 2);
  NSWindow *w = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, fr.size.width, fr.size.height)
    styleMask:NSBorderlessWindowMask backing:NSBackingStoreBuffered defer:NO];
  LWPanelView *v = [[LWPanelView alloc] initWithFrame:fr delegate:nil];
  [w setContentView:v];
  [w orderFront:nil];
  spin(0.5);
  save(v, [dir stringByAppendingPathComponent:@"1-panel.png"]);
  [v setValue:[NSNumber numberWithInt:LWButtonRestart] forKey:@"armed"];
  save(v, [dir stringByAppendingPathComponent:@"2-restart.png"]);
  [v setValue:[NSNumber numberWithInt:LWButtonShutDown] forKey:@"armed"];
  save(v, [dir stringByAppendingPathComponent:@"3-shutdown.png"]);
  _exit(0);
  RELEASE (pool);
}
