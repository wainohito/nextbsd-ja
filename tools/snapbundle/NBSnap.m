/* NBSnap: load into any GNUstep app (-GSAppKitUserBundles '(.../NBSnap.bundle)')
   with NBSNAP_DIR set, and a few seconds after launch every visible window
   is drawn to NBSNAP_DIR/APP-N.png and the app exits. For checking
   translations without clicking through the real screen.
   NBSNAP_DELAY: seconds to wait (default 3).
   NBSNAP_ACTIONS: action messages to send first, one round each, e.g.
   "orderFrontStandardAboutPanel: preferences:" (sent to the first
   responder, then the app delegate); windows are drawn after each. */
#import <AppKit/AppKit.h>
#include <stdlib.h>
#include <unistd.h>

@interface NBSnap : NSObject
@end

static void quiet(NSException *e)
{
  fprintf(stderr, "NBSnap: uncaught %s: %s\n", [[e name] UTF8String], [[e reason] UTF8String]);
  _exit(3);
}

static void save(NSView *v, NSString *path)
{
  NSRect r = [v bounds];
  if (r.size.width < 2 || r.size.height < 2)
    return;
  [v display];
  NSBitmapImageRep *rep = [v bitmapImageRepForCachingDisplayInRect: r];
  [v cacheDisplayInRect: r toBitmapImageRep: rep];
  [[rep representationUsingType: NSPNGFileType properties: [NSDictionary dictionary]]
    writeToFile: path atomically: YES];
}

@implementation NBSnap
+ (void) load
{
  if (getenv("NBSNAP_DIR") == NULL)
    return;
  NSSetUncaughtExceptionHandler(quiet);
  [[NSNotificationCenter defaultCenter] addObserver: self
    selector: @selector(launched:) name: NSApplicationDidFinishLaunchingNotification object: nil];
}
+ (void) launched: (NSNotification *)n
{
  const char *d = getenv("NBSNAP_DELAY");
  [self performSelector: @selector(snap) withObject: nil afterDelay: d ? atof(d) : 3.0];
}
static int shot = 0;
static NSMutableString *snaplog;

+ (void) round: (NSString *)label
{
  NSString *dir = [NSString stringWithUTF8String: getenv("NBSNAP_DIR")];
  NSString *app = [[NSProcessInfo processInfo] processName];
  NSEnumerator *e = [[NSApp windows] objectEnumerator];
  NSWindow *w;
  while ((w = [e nextObject]) != nil)
    {
      if (![w isVisible] || [[w contentView] bounds].size.width < 2)
        continue;
      NSString *f = [NSString stringWithFormat: @"%@-%02d.png", app, shot++];
      save([w contentView], [dir stringByAppendingPathComponent: f]);
      [snaplog appendFormat: @"%@\t%@\t%@\t%@\n", f, label, NSStringFromClass([w class]), [w title]];
    }
}

+ (void) snap
{
  NSString *dir = [NSString stringWithUTF8String: getenv("NBSNAP_DIR")];
  NSString *app = [[NSProcessInfo processInfo] processName];
  const char *a = getenv("NBSNAP_ACTIONS");
  NSEnumerator *e;
  NSString *action;
  snaplog = [NSMutableString string];
  [self round: @"launch"];
  e = [[[NSString stringWithUTF8String: a ? a : ""] componentsSeparatedByString: @" "] objectEnumerator];
  while ((action = [e nextObject]) != nil)
    {
      SEL sel;
      if ([action length] == 0)
        continue;
      /* Class.selector: sent to the class's shared instance, or the class. */
      if ([action rangeOfString: @"."].length > 0)
        {
          NSArray *p = [action componentsSeparatedByString: @"."];
          id t = NSClassFromString([p objectAtIndex: 0]);
          sel = NSSelectorFromString([p objectAtIndex: 1]);
          if ([t respondsToSelector: @selector(sharedInstance)])
            t = [t sharedInstance];
          if ([t respondsToSelector: sel])
            [t performSelector: sel withObject: nil];
        }
      else if ((sel = NSSelectorFromString(action)),
               ![NSApp sendAction: sel to: nil from: nil]
          && [[NSApp delegate] respondsToSelector: sel])
        [[NSApp delegate] performSelector: sel withObject: nil];
      [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 1.5]];
      [self round: action];
    }
  [snaplog writeToFile: [dir stringByAppendingPathComponent:
    [app stringByAppendingString: @".txt"]] atomically: YES encoding: NSUTF8StringEncoding error: NULL];
  _exit(0);
}
@end
