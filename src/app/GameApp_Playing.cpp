// GameApp_Playing.cpp - UpdatePlaying implementation
#include "app/GameApp.h"
#include "raymath.h"
#include "core/MathUtil.h"
#include "core/Viewport.h"
#include "world/Collision.h"
#include "game/Combat.h"
#include <algorithm>
#include <cmath>
using namespace ac::cfg;
namespace ac::app {
void GameApp::UpdatePlaying(float dt, const ui::UIContext& ui) {
    const bool blocked = optionsOpen_ || !player_.alive;
    auto keyDown = [blocked](int k) { return !blocked && IsKeyDown(k); };
    auto keyPressed = [blocked](int k) { return !blocked && IsKeyPressed(k); };
    if (gameMode_==GameMode::Endless) {
        world::UpdateEndless(currentMap_, endlessState_, player_.pos.x);
        endlessSpawnTimer_ -= dt;
        if (endlessSpawnTimer_ <= 0) {
            float camR = cam_.target.x + VIRTUAL_W*0.5f;
            ent::SpawnEndlessBot(bots_, currentMap_, camR, params_);
            endlessSpawnTimer_ = std::max(1.5f, 4.0f - endlessState_.score*0.01f);
        }
        float camL = cam_.target.x - VIRTUAL_W;
        bots_.erase(std::remove_if(bots_.begin(),bots_.end(),[camL](const ent::Actor& b){return b.pos.x<camL-100;}),bots_.end());
    }

    // Update moving blocks
    world::UpdateMovingBlocks(currentMap_, dt);

    // Tuned physics constants
    const float maxSpeed=126,gravity=740,fallMult=1.35f,jumpVel=-305,maxFall=480,jumpCutMult=1.85f;
    const float accelG=28,accelA=16,brakeG=36,brakeA=8,coyoteTime=0.10f,jumpBuffer=0.10f;
    float wish=0;
    if(keyDown(KEY_A)) wish-=1;
    if(keyDown(KEY_D)) wish+=1;
    wish=std::clamp(wish,-1.0f,1.0f);
    if(wish>0.01f) facing_=1; else if(wish<-0.01f) facing_=-1;
    if(keyPressed(KEY_ONE)) playerWeapon_=game::WeaponType::Rifle;
    if(keyPressed(KEY_TWO)) playerWeapon_=game::WeaponType::Sniper;
    if(keyPressed(KEY_THREE)) playerWeapon_=game::WeaponType::Shotgun;
    if(keyPressed(KEY_FOUR)) playerWeapon_=game::WeaponType::Launcher;
    int wi=(int)playerWeapon_;
    game::WeaponSpec wspec=game::GetWeaponSpec(playerWeapon_,params_);
    if(keyPressed(KEY_R)&&!reloading_&&ammo_[wi]<wspec.magSize){reloading_=true;reloadTimer_=wspec.reloadTime;}
    if(reloading_){reloadTimer_-=dt;if(reloadTimer_<=0){ammo_[wi]=wspec.magSize;reloading_=false;}}
    bool jp=keyPressed(KEY_SPACE)||keyPressed(KEY_W);
    jumpHeld_=keyDown(KEY_SPACE)||keyDown(KEY_W);

    // --- Ladder logic ---
    // Check if player center is in a ladder tile
    int ladderTx = (int)std::floor((player_.pos.x + player_.size.x*0.5f) / TILE);
    int ladderTy = (int)std::floor((player_.pos.y + player_.size.y*0.5f) / TILE);
    bool onLadderTile = world::IsLadder(currentMap_, ladderTx, ladderTy);

    // W activates ladder (re-engages after jump-off)
    if (keyPressed(KEY_W) && onLadderTile && !playerOnLadder_) {
        playerOnLadder_ = true;
        playerLadderIgnore_ = false;
    }
    // SPACE jumps off ladder
    if (keyPressed(KEY_SPACE) && playerOnLadder_) {
        playerOnLadder_ = false;
        playerLadderIgnore_ = true;  // ignore ladder until W pressed
        player_.vel.y = jumpVel;
        jp = false;  // consume the jump
        if (assets_.sfxJump.frameCount > 0) PlaySound(assets_.sfxJump);
    }
    // If not on ladder tile anymore, reset
    if (!onLadderTile) {
        playerOnLadder_ = false;
        playerLadderIgnore_ = false;
    }

    // --- Drop-down logic ---
    dropDownTimer_ = std::max(0.0f, dropDownTimer_ - dt);
    playerDropDown_ = dropDownTimer_ > 0;
    if (keyPressed(KEY_S) && player_.onGround) {
        // Check if standing on a platform tile
        int feetTy = (int)std::floor((player_.pos.y + player_.size.y + 1.0f) / TILE);
        int feetTxL = (int)std::floor(player_.pos.x / TILE);
        int feetTxR = (int)std::floor((player_.pos.x + player_.size.x - 0.001f) / TILE);
        if (world::IsPlatform(currentMap_, feetTxL, feetTy) || world::IsPlatform(currentMap_, feetTxR, feetTy)) {
            dropDownTimer_ = 0.2f;
            playerDropDown_ = true;
            player_.pos.y += 2.0f;  // nudge through
        }
    }

    if (playerOnLadder_) {
        // Ladder movement: W up, S down, A/D horizontal, no gravity
        float climbSpeed = 80.0f;
        player_.vel.y = 0;
        if (keyDown(KEY_W)) player_.vel.y = -climbSpeed;
        if (keyDown(KEY_S)) player_.vel.y = climbSpeed;
        if (!dashing_) {
            float d = wish * maxSpeed;
            bool hi = std::abs(wish) > 0.01f;
            player_.vel.x = hi ? math::Damp(player_.vel.x, d, accelG, dt) : math::Damp(player_.vel.x, 0, brakeG, dt);
        }
        player_.onGround = false;
        // Don't apply normal jump/gravity logic
        jp = false;
        jumpBufT_ = 0;
    }

    if(jp && !playerOnLadder_) jumpBufT_=jumpBuffer;
    jumpBufT_=std::max(0.0f,jumpBufT_-dt);
    bool ogp=player_.onGround;
    if(ogp){coyoteT_=coyoteTime;jumpsLeft_=2;} else coyoteT_=std::max(0.0f,coyoteT_-dt);
    bool tL=world::IsTouchingWallLeft(currentMap_,player_.pos,player_.size);
    bool tR=world::IsTouchingWallRight(currentMap_,player_.pos,player_.size);
    wallSliding_=false;wallDir_=0;
    if(!player_.onGround&&player_.vel.y>0&&!playerOnLadder_){
        if(tL&&wish<-0.01f){wallSliding_=true;wallDir_=-1;}
        if(tR&&wish>0.01f){wallSliding_=true;wallDir_=1;}
    }
    dashCd_=std::max(0.0f,dashCd_-dt);
    if(keyPressed(KEY_LEFT_SHIFT)&&dashCd_<=0&&player_.alive&&!dashing_){
        dashing_=true;dashTimer_=0.12f;dashCd_=0.8f;
        player_.vel.x=(float)facing_*420;player_.vel.y=0;
        if (playerOnLadder_) { playerOnLadder_ = false; playerLadderIgnore_ = true; }
    }
    if(dashing_){dashTimer_-=dt;if(dashTimer_<=0)dashing_=false;}
    if(!dashing_&&!playerOnLadder_){
        float la=ogp?accelG:accelA,lb=ogp?brakeG:brakeA;
        float d=wish*maxSpeed; bool hi=std::abs(wish)>0.01f;
        // Preserve momentum if exceeding maxSpeed
        if (std::abs(player_.vel.x) > maxSpeed && (!hi || std::signbit(player_.vel.x) == std::signbit(wish))) {
            float overspeedFriction = ogp ? brakeG : 1.2f; // very low air friction
            player_.vel.x = math::Damp(player_.vel.x, 0, overspeedFriction, dt);
        } else {
            player_.vel.x=hi?math::Damp(player_.vel.x,d,la,dt):math::Damp(player_.vel.x,0,lb,dt);
        }
    }
    bool canJ=(ogp||coyoteT_>0);
    if(jumpBufT_>0&&player_.alive&&!playerOnLadder_){
        if(wallSliding_){player_.vel.x=(float)(-wallDir_)*180;player_.vel.y=jumpVel*0.85f;jumpBufT_=0;jumpsLeft_=1;wallSliding_=false;
            if (assets_.sfxJump.frameCount > 0) PlaySound(assets_.sfxJump);}
        else if(canJ){player_.vel.y=jumpVel;jumpBufT_=0;coyoteT_=0;jumpsLeft_--;
            if (assets_.sfxJump.frameCount > 0) PlaySound(assets_.sfxJump);}
        else if(jumpsLeft_>0){player_.vel.y=jumpVel*0.9f;jumpBufT_=0;jumpsLeft_--;
            if (assets_.sfxJump.frameCount > 0) PlaySound(assets_.sfxJump);
            ent::SpawnBurst(particles_,{player_.pos.x+player_.size.x*0.5f,player_.pos.y+player_.size.y},{200,200,220,180},6,15,50);}
    }
    if(!dashing_&&!playerOnLadder_){
        float g=player_.vel.y>=0?gravity*fallMult:gravity;
        // Do not cut jump if it was a huge explosion boost (e.g. vel.y < -350)
        if(!jumpHeld_&&player_.vel.y<0&&player_.vel.y>-350.0f) g*=jumpCutMult;
        if(keyDown(KEY_S)&&player_.vel.y>0) g*=1.12f;
        if(wallSliding_){player_.vel.y=std::min(player_.vel.y,maxFall*0.18f);
            ent::SpawnBurst(particles_,{player_.pos.x+(wallDir_>0?player_.size.x:0),player_.pos.y+player_.size.y*0.5f},{180,180,190,120},1,5,20);}
        else{player_.vel.y+=g*dt;player_.vel.y=std::min(player_.vel.y,maxFall);}
    }
    bool anyG=false;float rem=dt;const float stp=1.0f/120;
    while(rem>0){float h=std::min(rem,stp);bool sg=false;
        world::MoveAndCollide(currentMap_,player_.pos,player_.vel,player_.size,sg,h,playerDropDown_);
        if(sg)anyG=true;
        rem-=h;}
    // Collide with moving blocks
    world::CollideMovingBlocks(currentMap_, player_.pos, player_.vel, player_.size, anyG);
    player_.onGround=anyG;
    if(player_.pos.y>world::MapHeight(currentMap_)*TILE+32) { player_.hp=0; player_.alive=false; }
    if(gameMode_==GameMode::Arena) world::ClampToMap(currentMap_,player_.pos);
    player_.shootCd=std::max(0.0f,player_.shootCd-dt);
    for(auto&b:bots_){b.shootCd=std::max(0.0f,b.shootCd-dt);b.hitT=std::max(0.0f,b.hitT-dt);}
    player_.hitT=std::max(0.0f,player_.hitT-dt);
    hitFlash_=std::max(0.0f,hitFlash_-dt);
    camShakeT_=std::max(0.0f,camShakeT_-dt);
    camShake_=math::Damp(camShake_,camShakeT_>0?1.0f:0.0f,14,dt);
    Vector2 mw=GetScreenToWorld2D(ui.mouse,cam_);
    playerAimPoint_=mw;
    Vector2 pc{player_.pos.x+player_.size.x*0.5f,player_.pos.y+player_.size.y*0.5f};
    Vector2 bd=Vector2Subtract(mw,pc);
    Vector2 muzzle=ui::GetWeaponMuzzlePosition(playerWeapon_,pc,mw);
    Vector2 aimDirection=Vector2Subtract(mw,pc);
    aimStart_=muzzle;
    aimEnd_=world::TraceToSolid(currentMap_,muzzle,aimDirection,560,aimHit_);
    aimEndL_=aimEnd_;aimEndR_=aimEnd_;aimHitL_=aimHit_;aimHitR_=aimHit_;
    if(playerWeapon_==game::WeaponType::Shotgun){
        Vector2 nd=Vector2LengthSqr(aimDirection)<0.0001f?Vector2{1,0}:Vector2Normalize(aimDirection);
        aimEndL_=world::TraceToSolid(currentMap_,muzzle,Vector2Rotate(nd,-wspec.spreadRad),420,aimHitL_);
        aimEndR_=world::TraceToSolid(currentMap_,muzzle,Vector2Rotate(nd,wspec.spreadRad),420,aimHitR_);
    }
    game::TickShield(shieldHp_,shieldCd_,shieldNoDamageTimer_,dt);

    shieldActive_ = false;
    if (!blocked && sceneTransitionT_ <= 0.0f && IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && shieldCd_ <= 0.0f && shieldHp_ > 0.0f) {
        shieldActive_ = true;
    }

    const bool wantsToShoot = !blocked && sceneTransitionT_ <= 0.0f && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && player_.alive &&
                              !reloading_ && ammo_[wi] > 0 && !shieldActive_;
    if(wantsToShoot&&player_.shootCd<=0){
        Vector2 dir=Vector2LengthSqr(aimDirection)<0.0001f?Vector2{1,0}:Vector2Normalize(aimDirection);
        if(playerWeapon_==game::WeaponType::Launcher){
            float dist = Vector2Length(aimDirection);
            float lSpeed = std::clamp(dist * 2.5f, 100.0f, 900.0f);
            ent::ShootGrenade(grenades_,muzzle,dir,lSpeed,wspec.damagePerPellet);
        }
        else {for(int i=0;i<wspec.pellets;i++){float a=0;if(wspec.pellets>1)a=(float)GetRandomValue(-1000,1000)/1000.0f*wspec.spreadRad;
            ent::Shoot(projectiles_,muzzle,Vector2Rotate(dir,a),wspec.projectileSpeed,wspec.damagePerPellet,true);}}
        ammo_[wi]--;player_.shootCd=wspec.cooldown;
        // Play weapon sound
        if (playerWeapon_==game::WeaponType::Rifle && assets_.sfxShootRifle.frameCount > 0) PlaySound(assets_.sfxShootRifle);
        else if (playerWeapon_==game::WeaponType::Sniper && assets_.sfxShootSniper.frameCount > 0) PlaySound(assets_.sfxShootSniper);
        else if (playerWeapon_==game::WeaponType::Shotgun && assets_.sfxShootShotgun.frameCount > 0) PlaySound(assets_.sfxShootShotgun);
        else if (playerWeapon_==game::WeaponType::Launcher && assets_.sfxShootGrenade.frameCount > 0) PlaySound(assets_.sfxShootGrenade);
        int burst=playerWeapon_==game::WeaponType::Shotgun?8:(playerWeapon_==game::WeaponType::Sniper?10:4);
        ent::SpawnBurst(particles_,muzzle,{255,235,120,255},burst,20,80);
    }
    if(ammo_[wi]<=0&&!reloading_){reloading_=true;reloadTimer_=wspec.reloadTime;}

    for(auto&b:bots_){
        const ent::Actor* botTarget = player_.alive ? &player_ : nullptr;
        if (!botTarget) continue;
        ent::BotAI(currentMap_,b,*botTarget,params_,dt);
        // Also collide bots with moving blocks
        bool botG = b.onGround;
        world::CollideMovingBlocks(currentMap_, b.pos, b.vel, b.size, botG);
        b.onGround = botG;
        if(!b.alive) continue;
        
        // Line of sight check before shooting
        Vector2 bc{b.pos.x+b.size.x*0.5f,b.pos.y+b.size.y*0.5f};
        Vector2 targetCenter{botTarget->pos.x + botTarget->size.x * 0.5f,
                             botTarget->pos.y + botTarget->size.y * 0.5f};
        Vector2 bToP = Vector2Subtract(targetCenter, bc);
        bool hasLoS = false;
        if(Vector2Length(bToP) < 600.0f) { // Max range
            bool hitSolid = false;
            world::TraceToSolid(currentMap_, bc, bToP, Vector2Length(bToP), hitSolid);
            hasLoS = !hitSolid;
        }

        if(b.shootCd<=0 && hasLoS){
            Vector2 at=Vector2Add(targetCenter,Vector2Scale(botTarget->vel,std::min(0.45f,Vector2Length(bToP)/params_.botProjectileSpeed)));at.x+=(float)GetRandomValue(-1000,1000)/1000.0f*params_.botAimJitterPx;at.y+=(float)GetRandomValue(-1000,1000)/1000.0f*params_.botAimJitterPx;
            ent::Shoot(projectiles_,bc,Vector2Subtract(at,bc),params_.botProjectileSpeed,params_.botDamage,false);b.shootCd=params_.botFireInterval;}
    }
    size_t prevExplosions = explosions_.size();
    ent::UpdateGrenades(currentMap_,grenades_,explosions_,particles_,dt,[&](const ent::Grenade& g) {
        for(const auto& bot:bots_) if(bot.alive && CheckCollisionCircleRec(g.pos,g.radius,ent::GetActorHitbox(bot))) return true;
        return player_.alive && g.ownerSlot!=0 && (CheckCollisionCircleRec(g.pos,g.radius,ent::GetActorHitbox(player_)) ||
            (shieldActive_ && game::ShieldCoversPoint(g.pos,g.radius,player_,mw)));
    });
    (void)prevExplosions;
    for (const auto& blast : explosions_) if (blast.active && !blast.damageApplied) {
        game::BlastPlayer(blast,0,player_,mw,shieldHp_,shieldCd_,shieldNoDamageTimer_,shieldActive_);
    }
    ent::UpdateExplosions(explosions_,bots_,player_,particles_,pickups_,dt);

    for (auto& p : pickups_) {
        if (!p.active) continue;
        p.floatT += dt;
        p.pos.y += 200.0f * dt; // Gravity for pickup
        world::ClampToMap(currentMap_, p.pos);
        if (world::CircleHitsSolid(currentMap_, p.pos, p.radius)) {
            p.pos.y -= 200.0f * dt; // Simple stop
        }
        if (player_.alive && player_.hp < params_.playerHp && Vector2Distance(player_.pos, p.pos) < 20.0f) {
            player_.hp = std::min(params_.playerHp, player_.hp + p.hpAmount);
            p.active = false;
            ent::SpawnBurst(particles_, p.pos, {50, 255, 100, 255}, 10, 20, 60);
            if (assets_.sfxPickup.frameCount > 0) PlaySound(assets_.sfxPickup);
        }
    }
    // Remove inactive pickups
    pickups_.erase(std::remove_if(pickups_.begin(), pickups_.end(), [](const ent::Pickup& p) { return !p.active; }), pickups_.end());

    // Small spatial steps prevent fast sniper bullets tunneling through shields/bodies.
    for (auto& p : projectiles_) {
        p.life -= dt;
        if (p.life <= 0) continue;
        int steps = std::max(1,static_cast<int>(std::ceil(Vector2Length(p.vel)*dt)));
        Vector2 step = Vector2Scale(p.vel,dt/steps);
        for (int n=0; n<steps && p.life>0; ++n) {
            p.pos = Vector2Add(p.pos,step);
            if (world::CircleHitsSolid(currentMap_,p.pos,p.radius)) { p.life=0; break; }
            // Check shields/players before bots at each spatial step.
            if (game::HitPlayer(p,0,player_,mw,shieldHp_,shieldCd_,shieldNoDamageTimer_,shieldActive_)) {
                ent::SpawnBurst(particles_,p.pos,{140,200,255,255},8,20,80);
                hitFlash_=0.12f; camShakeT_=0.14f;
                if (assets_.sfxHit.frameCount>0) PlaySound(assets_.sfxHit);
            }
            if (!p.fromPlayer || p.life<=0) continue;
            for (auto& b : bots_) if (b.alive && ent::ProjectileHitsActor(p,b)) {
                b.hp=std::max(0,b.hp-p.damage); b.alive=b.hp>0; b.hitT=0.12f;
                if (!b.alive && GetRandomValue(1,100)<=20) pickups_.push_back({b.pos,6,20,true,0});
                ent::SpawnBurst(particles_,p.pos,{255,180,120,255},10,28,110);
                p.life=0; break;
            }
        }
    }
    projectiles_.erase(std::remove_if(projectiles_.begin(),projectiles_.end(),[](const ent::Projectile&p){return p.life<=0;}),projectiles_.end());
    int ba=0;for(const auto&b:bots_)if(b.alive)ba++;
    if(!player_.alive) scene_=Scene::GameOver;
    if(gameMode_==GameMode::Arena&&ba==0) scene_=Scene::GameOver;
    Vector2 dt2{player_.pos.x+player_.size.x*0.5f,player_.pos.y+player_.size.y*0.5f};
    cam_.target=Vector2Lerp(cam_.target,dt2,1-std::exp(-8*dt));
}

}  // namespace ac::app
