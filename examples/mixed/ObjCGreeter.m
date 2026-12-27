#import <Foundation/Foundation.h>
#import "ObjCGreeter.h"
#import "Mixed-Swift.h"

@implementation ObjCGreeter

+ (NSString *)engineName {
    return @"stlc-objc";
}

- (NSString *)greetWithName:(NSString *)name {
    return [NSString stringWithFormat:@"Hello, %@ from Obj-C!", name];
}

- (NSInteger)addA:(NSInteger)a b:(NSInteger)b {
    return a + b;
}

- (NSString *)roundTripWithText:(NSString *)text {
    NSInteger doubled = [SwiftBrain doubleValue:21];
    SwiftBrain *brain = [[SwiftBrain alloc] init];
    NSString *tagged = [brain tagWithText:text];
    return [NSString stringWithFormat:@"%@ (21*2=%ld)", tagged, (long)doubled];
}

@end
