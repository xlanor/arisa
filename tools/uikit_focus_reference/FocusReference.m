#import <UIKit/UIKit.h>
#import <objc/message.h>
#import <objc/runtime.h>

@interface ReferenceItem : UIView
@property(nonatomic, copy) NSString* name;
@end

@implementation ReferenceItem
- (BOOL)canBecomeFocused {
  return YES;
}
@end

@interface FocusDriver : NSObject
- (instancetype)initWithWindow:(UIWindow*)window;
- (void)measure:(NSString*)layouts into:(NSString*)output;
@end

@implementation FocusDriver {
  UIWindow* _window;
  UIFocusSystem* _system;
}

+ (void)allowFocusWithoutHardware {
  NSDictionary<NSString*, NSNumber*>* forced = @{
    @"requiredInputDevices" : @0,
    @"focusDeferral" : @0,
    @"wantsFocusSystemForScene:" : @1,
    @"_shouldOverrideFocusSystemEnabledForScene:" : @1,
  };
  for (NSString* profile in @[ @"_UIFocusBehavior_IOS", @"_UIFocusBehavior_TV" ]) {
    for (NSString* name in forced) {
      long value = forced[name].longValue;
      Method method = class_getInstanceMethod(NSClassFromString(profile), NSSelectorFromString(name));
      if (method != NULL) {
        method_setImplementation(method, imp_implementationWithBlock(^long(void* object, void* argument) {
                                   return value;
                                 }));
      }
    }
  }
}

- (instancetype)initWithWindow:(UIWindow*)window {
  if ((self = [super init])) {
    _window = window;
    _system = [UIFocusSystem focusSystemForEnvironment:window];
    NSAssert(_system != nil, @"UIKit gave the window no focus system");
    id controller = ((id(*)(id, SEL))objc_msgSend)(NSClassFromString(@"_UIFocusBehavior_TV"),
                                                   NSSelectorFromString(@"sharedInstance"));
    ((void (*)(id, SEL, id))objc_msgSend)(_system, NSSelectorFromString(@"setBehavior:"), controller);
  }
  return self;
}

- (void)focus:(UIView*)item {
  ((BOOL(*)(id, SEL, id))objc_msgSend)(_system, NSSelectorFromString(@"_uiktest_updateFocusToItem:"), item);
  NSAssert(_system.focusedItem == (id)item, @"UIKit refused to focus %@", item);
}

- (void)press:(UIFocusHeading)heading {
  id movement = ((id(*)(id, SEL, NSUInteger, NSUInteger, BOOL, BOOL, BOOL, NSInteger, NSUInteger))objc_msgSend)(
      [NSClassFromString(@"_UIFocusMovementInfo") alloc],
      NSSelectorFromString(@"initWithHeading:linearHeading:isInitial:shouldLoadScrollableContainer:looping:"
                           @"groupFilter:inputType:"),
      heading, 0, YES, YES, NO, 0, 0);
  id search = ((id(*)(id, SEL))objc_msgSend)(NSClassFromString(@"_UIFocusSearchInfo"),
                                             NSSelectorFromString(@"defaultInfo"));
  id request = ((id(*)(id, SEL, id))objc_msgSend)([NSClassFromString(@"_UIFocusMovementRequest") alloc],
                                                  NSSelectorFromString(@"initWithFocusSystem:"), _system);
  ((void (*)(id, SEL, id))objc_msgSend)(request, NSSelectorFromString(@"setMovementInfo:"), movement);
  ((void (*)(id, SEL, id))objc_msgSend)(request, NSSelectorFromString(@"setSearchInfo:"), search);
  ((BOOL(*)(id, SEL, id))objc_msgSend)(_system, NSSelectorFromString(@"_performFocusMovement:"), request);
}

- (UIView*)canvas {
  UIView* root = _window.rootViewController.view;
  [root.subviews makeObjectsPerformSelector:@selector(removeFromSuperview)];
  UIView* canvas = [[UIView alloc] initWithFrame:CGRectMake(10, 60, 800, 600)];
  [root addSubview:canvas];
  return canvas;
}

- (ReferenceItem*)item:(NSString*)name frame:(CGRect)frame in:(UIView*)parent {
  ReferenceItem* item = [[ReferenceItem alloc] initWithFrame:frame];
  item.name = name;
  [parent addSubview:item];
  return item;
}

- (NSString*)land:(ReferenceItem*)item heading:(UIFocusHeading)heading {
  [self focus:item];
  [self press:heading];
  id landed = _system.focusedItem;
  return landed == item ? @"-" : ((ReferenceItem*)landed).name;
}

- (void)record:(NSString*)layout
         items:(NSArray<ReferenceItem*>*)items
            as:(NSString*)kind
          into:(NSMutableString*)output {
  NSDictionary<NSString*, NSNumber*>* headings = @{
    @"up" : @(UIFocusHeadingUp),
    @"down" : @(UIFocusHeadingDown),
    @"left" : @(UIFocusHeadingLeft),
    @"right" : @(UIFocusHeadingRight),
  };
  for (ReferenceItem* item in items) {
    for (NSString* direction in @[ @"up", @"down", @"left", @"right" ]) {
      [output appendFormat:@"%@\t%@\t%@\t%@\t%@\n", kind, layout, item.name, direction,
                           [self land:item heading:headings[direction].unsignedIntegerValue]];
    }
  }
}

- (UIView*)section:(CGRect)frame in:(UIView*)canvas {
  UIView* section = [[UIView alloc] initWithFrame:frame];
  [canvas addSubview:section];
  UILayoutGuide* guide = [NSClassFromString(@"UIFocusContainerGuide") new];
  [section addLayoutGuide:guide];
  [NSLayoutConstraint activateConstraints:@[
    [guide.leadingAnchor constraintEqualToAnchor:section.leadingAnchor],
    [guide.trailingAnchor constraintEqualToAnchor:section.trailingAnchor],
    [guide.topAnchor constraintEqualToAnchor:section.topAnchor],
    [guide.bottomAnchor constraintEqualToAnchor:section.bottomAnchor],
  ]];
  return section;
}

- (void)settle:(UIScrollView*)scroller {
  CGPoint before;
  int steady = 0;
  while (steady < 4) {
    before = scroller.contentOffset;
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.04]];
    steady = CGPointEqualToPoint(before, scroller.contentOffset) ? steady + 1 : 0;
  }
}

- (void)scroll:(NSArray<NSString*>*)fields into:(NSMutableString*)output {
  CGFloat viewport = fields[2].doubleValue;
  CGFloat length = fields[3].doubleValue;
  CGFloat spacing = fields[4].doubleValue;
  NSInteger count = fields[5].integerValue;
  UIScrollView* scroller = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 400, viewport)];
  scroller.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
  scroller.contentSize = CGSizeMake(400, spacing + count * (length + spacing));
  [[self canvas] addSubview:scroller];
  NSMutableArray<ReferenceItem*>* items = [NSMutableArray new];
  for (NSInteger index = 0; index < count; ++index) {
    CGRect frame = CGRectMake(10, spacing + index * (length + spacing), 300, length);
    [items addObject:[self item:[NSString stringWithFormat:@"%ld", (long)index] frame:frame in:scroller]];
  }
  [_window layoutIfNeeded];
  [self focus:items[0]];
  scroller.contentOffset = CGPointZero;
  for (NSString* direction in @[ @"down", @"up" ]) {
    UIFocusHeading heading = [direction isEqual:@"down"] ? UIFocusHeadingDown : UIFocusHeadingUp;
    for (NSInteger step = 1; step < count; ++step) {
      [self press:heading];
      [self settle:scroller];
      [output appendFormat:@"scroll\t%@\t%@\t%@\t%.2f\n", [[fields subarrayWithRange:NSMakeRange(2, 4)]
                                                                 componentsJoinedByString:@"\t"],
                           direction, ((ReferenceItem*)_system.focusedItem).name, scroller.contentOffset.y];
    }
  }
}

- (void)measure:(NSString*)layouts into:(NSString*)output {
  NSString* text = [NSString stringWithContentsOfFile:layouts encoding:NSUTF8StringEncoding error:nil];
  NSMutableString* recorded = [NSMutableString new];
  NSMutableArray<ReferenceItem*>* items = [NSMutableArray new];
  UIView* canvas = nil;
  UIView* section = nil;
  UIView* panel = nil;
  NSString* layout = nil;
  for (NSString* line in [text componentsSeparatedByString:@"\n"]) {
    NSArray<NSString*>* fields = [line componentsSeparatedByString:@"\t"];
    NSString* kind = fields[0];
    CGRect frame = CGRectZero;
    if (fields.count == 6) {
      frame = CGRectMake(fields[2].doubleValue, fields[3].doubleValue, fields[4].doubleValue, fields[5].doubleValue);
    }
    if ([kind isEqual:@"panel"]) {
      panel = [[UIView alloc] initWithFrame:frame];
      [canvas addSubview:panel];
      [recorded appendFormat:@"panel\t%@\t%@\n", layout,
                             [[fields subarrayWithRange:NSMakeRange(1, 5)] componentsJoinedByString:@"\t"]];
      continue;
    }
    if ([kind isEqual:@"item"] || [kind isEqual:@"source"]) {
      UIView* parent = canvas;
      if (panel != nil) {
        parent = panel;
        frame = [canvas convertRect:frame toView:panel];
      }
      if (section != nil && [kind isEqual:@"item"]) {
        parent = section;
        frame = [canvas convertRect:frame toView:section];
      }
      [items addObject:[self item:fields[1] frame:frame in:parent]];
      [recorded appendFormat:@"item\t%@\t%@\n", layout,
                             [[fields subarrayWithRange:NSMakeRange(1, 5)] componentsJoinedByString:@"\t"]];
      continue;
    }
    if (items.count > 0) {
      [_window layoutIfNeeded];
      if (section != nil) {
        [recorded appendFormat:@"land\t%@\t%@\tright\t%@\n", layout, items[0].name,
                               [self land:items[0] heading:UIFocusHeadingRight]];
      } else {
        [self record:layout items:items as:panel != nil ? @"step" : @"move" into:recorded];
      }
      [items removeAllObjects];
      panel = nil;
    }
    if ([kind isEqual:@"scroll"]) {
      [self scroll:fields into:recorded];
      continue;
    }
    canvas = [self canvas];
    layout = fields.count > 1 ? fields[1] : nil;
    section = [kind isEqual:@"section"] ? [self section:frame in:canvas] : nil;
  }
  [recorded writeToFile:output atomically:YES encoding:NSUTF8StringEncoding error:nil];
}
@end

@interface ReferenceScene : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow* window;
@end

@implementation ReferenceScene
- (void)scene:(UIScene*)scene
    willConnectToSession:(UISceneSession*)session
                 options:(UISceneConnectionOptions*)options {
  self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
  self.window.rootViewController = [UIViewController new];
  [self.window makeKeyAndVisible];
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
    NSArray<NSString*>* arguments = NSProcessInfo.processInfo.arguments;
    @try {
      [[[FocusDriver alloc] initWithWindow:self.window] measure:arguments[1] into:arguments[2]];
    } @catch (NSException* exception) {
      fprintf(stderr, "%s\n", exception.reason.UTF8String);
      _exit(1);
    }
    _exit(0);
  });
}
@end

@interface ReferenceApp : UIResponder <UIApplicationDelegate>
@end

@implementation ReferenceApp
- (UISceneConfiguration*)application:(UIApplication*)application
    configurationForConnectingSceneSession:(UISceneSession*)session
                                   options:(UISceneConnectionOptions*)options {
  UISceneConfiguration* configuration = [[UISceneConfiguration alloc] initWithName:nil sessionRole:session.role];
  configuration.delegateClass = ReferenceScene.class;
  return configuration;
}
@end

int main(int count, char** values) {
  @autoreleasepool {
    [FocusDriver allowFocusWithoutHardware];
    return UIApplicationMain(count, values, nil, @"ReferenceApp");
  }
}
