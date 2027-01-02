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
// Build 73: niveis atuais (0..5) e ultima chamada do jogo, em atomicos
// p/ leitura fora da fila de audio (tela de ajustes e log da ponte).
std::atomic<int> sMusicLevel{kDefaultSoundLevel};
std::atomic<int> sEffectsLevel{kDefaultSoundLevel};
std::atomic<unsigned> sGameVolumeSequence{0};
std::atomic<int> sGameVolumeChannel{0};
std::atomic<int> sGameVolumeLevel{0};
std::atomic<int> sGameVolumeMaxLevel{0};
std::string sSoundsRoot;
bool sSessionReady=false;
bool sObserversReady=false;
bool sLevelsLoaded=false;
// Padrao confortavel 3/5 (build 73), nao o maximo: vale ate carregar
// o nivel persistido ou o jogo mandar o nivel salvo dele.
float sMusicVolume=destiniaSoundLevelToVolume(kDefaultSoundLevel);
float sEffectsVolume=destiniaSoundLevelToVolume(kDefaultSoundLevel);

// Mesmas chaves da tela de ajustes do host (destinia_settings.h).
AVAudioPlayer *sMusicPlayer=nil;
NSMutableDictionary<NSNumber *,AVAudioPlayer *> *sEffectPlayers=nil;
NSString *const kMusicVolumeDefaultsKey=@"destinia.settings.musicVolume";
NSString *const kEffectsVolumeDefaultsKey=@"destinia.settings.effectsVolume";

// So roda na fila de audio, uma vez: nivel persistido entre aberturas
// (padrao 3/3 sem nada salvo). Nao sobrescreve nivel que o jogo ja
// tenha mandado nesta sessao (sequence > 0).
void LoadPersistedLevelsLocked() {
    if (sLevelsLoaded) return;
    sLevelsLoaded=true;
    if (sGameVolumeSequence.load()>0) return;
    NSUserDefaults *defaults=[NSUserDefaults standardUserDefaults];
    auto loadLevel=[&](NSString *key,std::atomic<int> &level,float &volume) {
        if (![defaults objectForKey:key]) return;
        int value=static_cast<int>([defaults integerForKey:key]);
        if (value<0) value=0;
        if (value>kMaxSoundLevel) value=kMaxSoundLevel;
        level.store(value);
        volume=destiniaSoundLevelToVolume(value);
    };
    loadLevel(kMusicVolumeDefaultsKey,sMusicLevel,sMusicVolume);
    loadLevel(kEffectsVolumeDefaultsKey,sEffectsLevel,sEffectsVolume);
    if (sMusicPlayer) sMusicPlayer.volume=sMusicVolume;
    for (AVAudioPlayer *player in sEffectPlayers.allValues)
        player.volume=sEffectsVolume;
}
bool sMusicWasPlaying=false;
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
        LoadPersistedLevelsLocked();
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
        LoadPersistedLevelsLocked();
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

void SoundManager::setVolume(int channel,int level,int maxLevel) {
    // Registro p/ o log da ponte (argumentos reais do jogo).
    sGameVolumeChannel.store(channel);
    sGameVolumeLevel.store(level);
    sGameVolumeMaxLevel.store(maxLevel);
    sGameVolumeSequence.fetch_add(1);
    const float volume=destiniaSoundLevelToVolume(level,maxLevel);
    const int scale5=destiniaSoundLevelToScale5(level,maxLevel);
    dispatch_async(SoundQueue(),^{
        sLevelsLoaded=true; // nivel explicito manda, nao recarrega
        NSUserDefaults *defaults=[NSUserDefaults standardUserDefaults];
        if (channel==1) {
            sMusicVolume=volume;
            sMusicLevel.store(scale5);
            [defaults setInteger:scale5 forKey:kMusicVolumeDefaultsKey];
            if (sMusicPlayer) sMusicPlayer.volume=volume;
        } else {
            sEffectsVolume=volume;
            sEffectsLevel.store(scale5);
            [defaults setInteger:scale5 forKey:kEffectsVolumeDefaultsKey];
            for (AVAudioPlayer *player in sEffectPlayers.allValues)
                player.volume=volume;
        }
    });
}

int SoundManager::musicLevel() const { return sMusicLevel.load(); }
int SoundManager::effectsLevel() const { return sEffectsLevel.load(); }

SoundManager::GameVolumeCall SoundManager::lastGameVolumeCall() const {
    GameVolumeCall call;
    call.sequence=sGameVolumeSequence.load();
    call.channel=sGameVolumeChannel.load();
    call.level=sGameVolumeLevel.load();
    call.maxLevel=sGameVolumeMaxLevel.load();
    return call;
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
