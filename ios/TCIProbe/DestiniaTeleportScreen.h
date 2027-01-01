#pragma once
#import <UIKit/UIKit.h>
#import "DestiniaScreens.h"

@interface DestiniaTeleportScreen : UIViewController <DestiniaNativeScreen>
// Atualizar na thread principal. available inclui o estado de gameplay.
@property(nonatomic) int currentArea;
@property(nonatomic) int currentMap;
@property(nonatomic) int64_t gold;
@property(nonatomic) BOOL available;
@property(nonatomic, copy, nullable) void (^teleportHandler)(int index);
@end
