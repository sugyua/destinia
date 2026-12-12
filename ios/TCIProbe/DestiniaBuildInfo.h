#pragma once
#import <Foundation/Foundation.h>

static inline NSString *DestiniaBundleVersion(void) {
    return [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"] ?: @"0.0.0";
}

static inline NSInteger DestiniaBuildNumber(void) {
    NSString *build = [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleVersion"];
    return build.integerValue;
}

static inline NSString *DestiniaTelemetryVersion(void) {
    NSArray<NSString *> *parts = [DestiniaBundleVersion() componentsSeparatedByString:@"."];
    // The existing Drive receiver accepts three version components and a separate build.
    return parts.count >= 3
        ? [[parts subarrayWithRange:NSMakeRange(0, 3)] componentsJoinedByString:@"."]
        : @"0.0.0";
}
