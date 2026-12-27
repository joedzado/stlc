#import <Foundation/Foundation.h>

int main(void) {
    @autoreleasepool {
        NSString *s = @"OK: hello from objc2ftlc";
        puts([s UTF8String]);
    }
    return 0;
}
