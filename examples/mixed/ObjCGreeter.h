#import <Foundation/Foundation.h>

@interface ObjCGreeter : NSObject
+ (NSString *)engineName;
- (NSString *)greetWithName:(NSString *)name;
- (NSInteger)addA:(NSInteger)a b:(NSInteger)b;
- (NSString *)roundTripWithText:(NSString *)text;
@end
