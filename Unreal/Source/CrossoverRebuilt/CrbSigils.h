#pragma once
#include "CrbRitual.h"
namespace CrbRitual {
enum class EMotif { Edge, Sun, Web, Kindle, Pulse, Coins, Sweep, Plates, Quench, Blast, Deflect, Briar, Feather, Air, Tide, Current, Echo, Crystal, Cube, Mend, Experience, Draw, Volley, Brand, Loop, Shoal, Ripple, Frost, Chain, Ash, Return, Tines, Vortex, Bolt, Fan, Latch, Tunnel, Spirits, Steps };
struct FSeal { const TCHAR* Key;const TCHAR* Meaning;int Color;EMotif Motif;float Tone; };
constexpr int Silver=0xe0dcce, Gold=0xedbc65,Moss=0xa8ba74,Fire=0xf48a44,Iron=0xbdb2a4,Sea=0x89becb,Violet=0xc09dc9,Blood=0xc45c55;
inline constexpr FSeal Seals[]={
    {TEXT("minecraft:sharpness"),TEXT("Increases melee damage"),Silver,EMotif::Edge,110.f},
    {TEXT("minecraft:smite"),TEXT("Deals extra damage to undead"),Gold,EMotif::Sun,261.63f},
    {TEXT("minecraft:bane_of_arthropods"),TEXT("Slows and harms arthropods"),Moss,EMotif::Web,196.f},
    {TEXT("minecraft:fire_aspect"),TEXT("Ignites targets on contact"),Fire,EMotif::Kindle,130.81f},
    {TEXT("minecraft:knockback"),TEXT("Pushes enemies farther away"),Silver,EMotif::Pulse,293.66f},
    {TEXT("minecraft:looting"),TEXT("Improves creature drops"),Gold,EMotif::Coins,220.f},
    {TEXT("minecraft:sweeping"),TEXT("Strengthens sweeping strikes"),Silver,EMotif::Sweep,146.83f},
    {TEXT("minecraft:protection"),TEXT("Reduces incoming damage"),Gold,EMotif::Plates,329.63f},
    {TEXT("minecraft:fire_protection"),TEXT("Reduces fire damage and burn time"),Fire,EMotif::Quench,246.94f},
    {TEXT("minecraft:blast_protection"),TEXT("Dampens explosions"),Iron,EMotif::Blast,164.81f},
    {TEXT("minecraft:projectile_protection"),TEXT("Reduces projectile damage"),Silver,EMotif::Deflect,110.f},
    {TEXT("minecraft:thorns"),TEXT("May hurt attackers"),Moss,EMotif::Briar,261.63f},
    {TEXT("minecraft:feather_falling"),TEXT("Softens landing damage"),Silver,EMotif::Feather,196.f},
    {TEXT("minecraft:respiration"),TEXT("Extends underwater breathing"),Sea,EMotif::Air,130.81f},
    {TEXT("minecraft:aqua_affinity"),TEXT("Speeds underwater mining"),Sea,EMotif::Tide,293.66f},
    {TEXT("minecraft:depth_strider"),TEXT("Faster movement underwater"),Sea,EMotif::Current,220.f},
    {TEXT("minecraft:efficiency"),TEXT("Increases mining speed"),Gold,EMotif::Echo,146.83f},
    {TEXT("minecraft:fortune"),TEXT("Improves certain block drops"),Violet,EMotif::Crystal,329.63f},
    {TEXT("minecraft:silk_touch"),TEXT("Harvests intact blocks"),Silver,EMotif::Cube,246.94f},
    {TEXT("minecraft:unbreaking"),TEXT("Slows durability loss"),Iron,EMotif::Mend,164.81f},
    {TEXT("minecraft:mending"),TEXT("Repairs gear with experience"),Moss,EMotif::Experience,110.f},
    {TEXT("minecraft:power"),TEXT("Increases arrow damage"),Fire,EMotif::Draw,261.63f},
    {TEXT("minecraft:punch"),TEXT("Adds arrow knockback"),Gold,EMotif::Volley,196.f},
    {TEXT("minecraft:flame"),TEXT("Sets arrows alight"),Fire,EMotif::Brand,130.81f},
    {TEXT("minecraft:infinity"),TEXT("Conserves ordinary arrows"),Gold,EMotif::Loop,293.66f},
    {TEXT("minecraft:luck_of_the_sea"),TEXT("Improves fishing treasure odds"),Sea,EMotif::Shoal,220.f},
    {TEXT("minecraft:lure"),TEXT("Reduces fishing wait time"),Moss,EMotif::Ripple,146.83f},
    {TEXT("minecraft:frost_walker"),TEXT("Freezes water underfoot"),Sea,EMotif::Frost,329.63f},
    {TEXT("minecraft:binding_curse"),TEXT("Prevents removing worn gear"),Blood,EMotif::Chain,246.94f},
    {TEXT("minecraft:vanishing_curse"),TEXT("Gear disappears upon death"),Blood,EMotif::Ash,164.81f},
    {TEXT("minecraft:loyalty"),TEXT("Returns a thrown trident"),Violet,EMotif::Return,110.f},
    {TEXT("minecraft:impaling"),TEXT("Harms aquatic creatures"),Sea,EMotif::Tines,261.63f},
    {TEXT("minecraft:riptide"),TEXT("Launches you through water"),Sea,EMotif::Vortex,196.f},
    {TEXT("minecraft:channeling"),TEXT("Calls lightning in a storm"),Silver,EMotif::Bolt,130.81f},
    {TEXT("minecraft:multishot"),TEXT("Fires three projectiles"),Gold,EMotif::Fan,293.66f},
    {TEXT("minecraft:quick_charge"),TEXT("Shortens crossbow reload"),Iron,EMotif::Latch,220.f},
    {TEXT("minecraft:piercing"),TEXT("Bolts penetrate targets"),Silver,EMotif::Tunnel,146.83f},
    {TEXT("minecraft:soul_speed"),TEXT("Hastens steps on soul sand"),Violet,EMotif::Spirits,329.63f},
    {TEXT("minecraft:swift_sneak"),TEXT("Faster movement while sneaking"),Moss,EMotif::Steps,246.94f},
};
inline const FSeal* Find(const FString& Id){
    for(auto& Entry:Seals)if(Id==Entry.Key)return &Entry;
    return nullptr;
}
inline void Simulate(FSession& R,int Action,double Now){
    if(!R.Lab)return;
    if(Action==5)R.Preview=(R.Preview+1)%UE_ARRAY_COUNT(Seals);
    R.Results.Reset();R.Item=TEXT("Laboratory");
    if(Action!=7){
        FString Id=Seals[R.Preview].Key;
        R.Results.Add(FChoice{Id,Id.Mid(10).Replace(TEXT("_"),TEXT(" "))});
    }
    R.Begin(Now,Action==7,true);
}
}
