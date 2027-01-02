#pragma once
#import "DestiniaScreens.h"
#import <UIKit/UIKit.h>

@interface DestiniaCatalogScreen : UIViewController <DestiniaNativeScreen>
@property(nonatomic, copy) NSString *assetsPath;
@end
