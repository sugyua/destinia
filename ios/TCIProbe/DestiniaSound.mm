// Som nativo iOS - Fase 2.
//
// AVAudioPlayer + AVAudioSession, tudo numa fila serial propria
// ("com.destinia.sound"). Nenhum metodo publico bloqueia quem chama:
// playSound/setVolume/pausa so enfileiram trabalho, entao a thread do
// quadro ARM32 nunca espera carregar ou decodificar audio.
//
// Categoria "Ambient": respeita o modo silencioso do iPhone e mistura
// com o audio de outros apps. Musica em loop; efeito reinicia se ja
// estiver tocando. Arquivo ausente e avisado uma vez no log e ignorado.
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#include "DestiniaSound.h"
#include <atomic>
#include <dispatch/dispatch.h>
#include <string>

namespace destinia {
namespace {

// Estado so tocado na fila de audio, salvo os atomicos.
std::atomic<bool> sEnabled{true};
std::atomic<bool> sBackgrounded{false};
std::atomic<int> sCurrentMusicId{-1};
std::string sSoundsRoot;
bool sSessionReady=false;
bool sObserversReady=false;
float sMusicVolume=1.0f;
float sEffectsVolume=1.0f;
bool sMusicWasPlaying=false;
AVAudioPlayer *sMusicPlayer=nil;
NSMutableDictionary<NSNumber *,AVAudioPlayer *> *sEffectPlayers=nil;
NSMutableSet<NSString *> *sMissingFiles=nil;

dispatch_queue_t SoundQueue() {
    static dispatch_queue_t queue=
        dispatch_queue_create("com.destinia.sound",DISPATCH_QUEUE_SERIAL);
    return queue;
}

void EnsureAudioSession() {
    if (sSessionReady) return;
    sSessionReady=true;
    NSError *error=nil;
    AVAudioSession *session=[AVAudioSession sharedInstance];
    // Ambient: respeita o modo silencioso e mistura com outros apps.
    if (![session setCategory:AVAudioSessionCategoryAmbient error:&error]) {
        NSLog(@"Destinia som: nao configurou sessao de audio: %@",error);
        return;
    }
    if (![session setActive:YES error:&error])
        NSLog(@"Destinia som: nao ativou sessao de audio: %@",error);
}

void EnsureObservers() {
    if (sObserversReady) return;
    sObserversReady=true;
    void (^registerNow)(void)=^{
        NSNotificationCenter *center=[NSNotificationCenter defaultCenter];
        [center addObserverForName:UIApplicationDidEnterBackgroundNotification
            object:nil queue:[NSOperationQueue mainQueue]
            usingBlock:^(NSNotification *note) {
                (void)note;
                SoundManager::shared().setBackgrounded(true);
            }];
        [center addObserverForName:UIApplicationWillEnterForegroundNotification
            object:nil queue:[NSOperationQueue mainQueue]
            usingBlock:^(NSNotification *note) {
                (void)note;
                SoundManager::shared().setBackgrounded(false);
            }];
    };
    if ([NSThread isMainThread]) registerNow();
    else dispatch_async(dispatch_get_main_queue(),registerNow);
}

// Procura o arquivo nas pastas candidatas, nesta ordem: a pasta passada
// por setSoundsRoot, <App>.app/res/raw (onde o workflow copia
// game/res/raw) e <App>.app/assets (reserva, caso os sons caiam la).
// So roda na fila de audio. Devolve nil quando nao existe.
// Defesa em profundidade: stringWithUTF8String devolve nil se a string C
// for invalida, e addObject:nil derruba o jogo. Um som ausente ou com
// caminho invalido so fica mudo, nunca trava.
NSURL *SoundFileURL(int soundId) {
    NSString *name=[NSString stringWithUTF8String:
        destiniaSoundFileName(soundId).c_str()];
    if (!name) return nil;
    NSMutableArray<NSString *> *dirs=[NSMutableArray array];
    if (!sSoundsRoot.empty()) {
        NSString *root=[NSString stringWithUTF8String:sSoundsRoot.c_str()];
        if (root) [dirs addObject:root];
    }
    NSString *bundle=[[NSBundle mainBundle] bundlePath];
    NSString *rawDir=[bundle stringByAppendingPathComponent:@"res/raw"];
    if (rawDir) [dirs addObject:rawDir];
    NSString *assetsDir=[bundle stringByAppendingPathComponent:@"assets"];
    if (assetsDir) [dirs addObject:assetsDir];
    NSFileManager *fm=[NSFileManager defaultManager];
    for (NSString *dir in dirs) {
        NSString *path=[dir stringByAppendingPathComponent:name];
        if ([fm fileExistsAtPath:path]) return [NSURL fileURLWithPath:path];
    }
    if (!sMissingFiles) sMissingFiles=[NSMutableSet set];
    if (![sMissingFiles containsObject:name]) {
        [sMissingFiles addObject:name];
        NSLog(@"Destinia som: arquivo ausente: %@",name);
    }
    return nil;
}

// So roda na fila de audio. Toca a musica em loop; se ja for a mesma
// faixa e estiver tocando, nao faz nada (igual ao host Windows).
void PlayMusicLocked(int soundId) {
    if (soundId==sCurrentMusicId.load() && sMusicPlayer &&
        sMusicPlayer.isPlaying)
        return;
    [sMusicPlayer stop];
    sMusicPlayer=nil;
    NSURL *url=SoundFileURL(soundId);
    if (!url) return;
    NSError *error=nil;
    AVAudioPlayer *player=
        [[AVAudioPlayer alloc] initWithContentsOfURL:url error:&error];
    if (!player) {
        NSLog(@"Destinia som: nao abriu %@: %@",url.lastPathComponent,error);
        return;
    }
    player.numberOfLoops=-1;
    player.volume=sMusicVolume;
    [player prepareToPlay];
    sMusicPlayer=player;
    sCurrentMusicId.store(soundId);
    sMusicWasPlaying=true;
    [player play];
}

// So roda na fila de audio. Efeito com cache e carregamento preguicoso:
// a primeira vez carrega e guarda; as proximas reutilizam. Se ja estiver
// tocando, recomeca do inicio.
void PlayEffectLocked(int soundId) {
    if (!sEffectPlayers) sEffectPlayers=[NSMutableDictionary dictionary];
    NSNumber *key=@(soundId);
    AVAudioPlayer *player=sEffectPlayers[key];
    if (!player) {
        NSURL *url=SoundFileURL(soundId);
        if (!url) return;
        NSError *error=nil;
        player=[[AVAudioPlayer alloc] initWithContentsOfURL:url error:&error];
        if (!player) {
            NSLog(@"Destinia som: nao abriu %@: %@",
                url.lastPathComponent,error);
            return;
        }
        player.volume=sEffectsVolume;
        [player prepareToPlay];
        sEffectPlayers[key]=player;
    }
    player.volume=sEffectsVolume;
    if (player.isPlaying) player.currentTime=0;
    [player play];
}

} // namespace

SoundManager &SoundManager::shared() {
    static SoundManager instance;
    return instance;
}

void SoundManager::setSoundsRoot(const std::string &root) {
    EnsureObservers();
    // Copia ANTES do dispatch_async e captura por valor: o bloco
    // capturava a referencia do parametro, mas o std::string temporario
    // da chamada (main.mm) morre no fim da expressao. O bloco roda
    // depois, lia memoria liberada e SoundFileURL explodia em
    // addObject:nil. Nunca capturar referencia de parametro em bloco async.
    std::string rootCopy=root;
    dispatch_async(SoundQueue(),^{
        sSoundsRoot=rootCopy;
        EnsureAudioSession();
    });
}

void SoundManager::setEnabled(bool enabled) {
    const bool was=sEnabled.exchange(enabled);
    if (was && !enabled) pauseAll();
    if (!was && enabled) resumeAll();
}

bool SoundManager::enabled() const {
    return sEnabled.load();
}

void SoundManager::playSound(int id) {
    if (!sEnabled.load()) return;
    dispatch_async(SoundQueue(),^{
        EnsureAudioSession();
        if (sBackgrounded.load()) {
            // Guarda a musica pedida para tocar ao voltar; efeito some.
            if (destiniaSoundIsMusic(id)) sCurrentMusicId.store(id);
            return;
        }
        if (destiniaSoundIsMusic(id)) PlayMusicLocked(id);
        else PlayEffectLocked(id);
    });
}

void SoundManager::setVolume(int channel,int level) {
    const float volume=destiniaSoundLevelToVolume(level);
    dispatch_async(SoundQueue(),^{
        if (channel==1) {
            sMusicVolume=volume;
            if (sMusicPlayer) sMusicPlayer.volume=volume;
        } else {
            sEffectsVolume=volume;
            for (AVAudioPlayer *player in sEffectPlayers.allValues)
                player.volume=volume;
        }
    });
}

void SoundManager::pauseAll() {
    dispatch_async(SoundQueue(),^{
        sMusicWasPlaying=sMusicPlayer && sMusicPlayer.isPlaying;
        if (sMusicWasPlaying) [sMusicPlayer pause];
        for (AVAudioPlayer *player in sEffectPlayers.allValues)
            if (player.isPlaying) [player pause];
    });
}

void SoundManager::resumeAll() {
    dispatch_async(SoundQueue(),^{
        if (sBackgrounded.load()) return;
        if (sMusicPlayer && sMusicWasPlaying) {
            sMusicWasPlaying=false;
            [sMusicPlayer play];
        } else if (!sMusicPlayer && sCurrentMusicId.load()>=0) {
            // Musica pedida enquanto estava em background: toca agora.
            PlayMusicLocked(sCurrentMusicId.load());
        }
        // Efeitos nao retomam no meio: sao curtos e o proximo play
        // recomeca do inicio.
    });
}

void SoundManager::setBackgrounded(bool backgrounded) {
    const bool was=sBackgrounded.exchange(backgrounded);
    if (was==backgrounded) return;
    if (backgrounded) pauseAll();
    else resumeAll();
}

int SoundManager::currentMusicId() const {
    return sCurrentMusicId.load();
}

} // namespace destinia
