// GameApp_Playing.cpp - UpdatePlaying implementation
#include "app/GameApp.h"
#include "net/NetHost.h"
#include "net/NetClient.h"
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
    // ENet must be serviced for the whole match, not only while the lobby is
    // visible. Otherwise reliable packets eventually stall and peers time out.
    if (isHosting_ && netHost_) netHost_->Poll();
    if (isClient_ && netClient_) {
        netClient_->Poll();
        if (netClient_->GetState() == net::ClientState::Disconnected) {
            lobbyStatus_ = netClient_->GetLastError();
            LeaveOnlineSession();
            scene_ = Scene::MenuMultiplayer;
            return;
        }
    }

    // Drain incoming chat messages from network
    if (isHosting_ && netHost_) {
        for (auto& e : netHost_->GetPendingChats()) chatMessages_.push_back(e);
        netHost_->ClearPendingChats();
    }
    if (isClient_ && netClient_) {
        for (auto& e : netClient_->GetPendingChats()) chatMessages_.push_back(e);
        netClient_->ClearPendingChats();
    }
    if (chatMessages_.size() > 30) chatMessages_.erase(chatMessages_.begin(), chatMessages_.begin() + (chatMessages_.size() - 30));

    // Chat input handling â€” T opens, Escape closes, Enter sends
    if (!optionsOpen_ && !chatOpen_ && IsKeyPressed(KEY_T)) {
        chatOpen_ = true;
        chatInput_.clear();
        if (isClient_) SendClientInput(0.0f, aimEnd_, false);
    }
    if (chatOpen_) {
        if (IsKeyPressed(KEY_ESCAPE)) { chatOpen_ = false; chatInput_.clear(); }
        if (IsKeyPressed(KEY_ENTER)) {
            if (!chatInput_.empty()) {
                chatMessages_.push_back({playerName_, chatInput_});
                if (isHosting_ && netHost_) netHost_->BroadcastChat(playerName_, chatInput_);
                else if (isClient_ && netClient_) netClient_->SendChatMessage(chatInput_);
            }
            chatOpen_ = false; chatInput_.clear();
        }
        int key = GetCharPressed();
        while (key > 0) {
            if (chatInput_.size() < 47 && key >= 32 && key < 127) chatInput_ += (char)key;
            key = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && !chatInput_.empty()) chatInput_.pop_back();
        if ((IsKeyDown(KEY_LEFT_CONTROL)||IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V)) {
            const char* clip = GetClipboardText();
            if (clip) for (const char* p = clip; *p && chatInput_.size() < 47; ++p)
                if (*p >= 32 && *p < 127) chatInput_ += *p;
        }
        if (isClient_) SendClientInput(0.0f, aimEnd_, false);

    }
    const bool blocked = chatOpen_ || optionsOpen_ || !player_.alive;
    auto keyDown = [blocked](int k) { return !blocked && IsKeyDown(k); };
    auto keyPressed = [blocked](int k) { return !blocked && IsKeyPressed(k); };
    if (onlineGameOver_) {
        if (isClient_) {
            SendClientInput(0.0f, aimEnd_, false);
            ApplyClientSnapshot(dt);
        } else if (isHosting_) {
            BroadcastHostSnapshot(dt);
        }
        return;
    }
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
    // Shield health is authoritative on the host.
    if (!isClient_) game::TickShield(shieldHp_,shieldCd_,shieldNoDamageTimer_,dt);

    shieldActive_ = false;
    if (!blocked && sceneTransitionT_ <= 0.0f && IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && shieldCd_ <= 0.0f && shieldHp_ > 0.0f) {
        shieldActive_ = true;
    }

    const bool wantsToShoot = !blocked && sceneTransitionT_ <= 0.0f && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && player_.alive &&
                              !reloading_ && ammo_[wi] > 0 && !shieldActive_;
    if(wantsToShoot&&player_.shootCd<=0){
        Vector2 dir=Vector2LengthSqr(aimDirection)<0.0001f?Vector2{1,0}:Vector2Normalize(aimDirection);
        if(!isClient_ && playerWeapon_==game::WeaponType::Launcher){
            float dist = Vector2Length(aimDirection);
            float lSpeed = std::clamp(dist * 2.5f, 100.0f, 900.0f);
            ent::ShootGrenade(grenades_,muzzle,dir,lSpeed,wspec.damagePerPellet);
        }
        else if(!isClient_){for(int i=0;i<wspec.pellets;i++){float a=0;if(wspec.pellets>1)a=(float)GetRandomValue(-1000,1000)/1000.0f*wspec.spreadRad;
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
    if (isHosting_) UpdateHostRemotePlayers(dt);

    // Only the host advances combat/world entities in a network match. Clients
    // predict their own movement and render the snapshots produced here.
    if (!isClient_) {
    for(auto&b:bots_){
        const ent::Actor* botTarget = player_.alive ? &player_ : nullptr;
        float nearestDistance = botTarget ? Vector2Distance(b.pos, player_.pos) : 1.0e30f;
        if (isHosting_) {
            for (int slot = 1; slot < net::MAX_PLAYERS; ++slot) {
                if (!networkPlayerActive_[slot] || !networkPlayers_[slot].alive) continue;
                const float distance = Vector2Distance(b.pos, networkPlayers_[slot].pos);
                if (!botTarget || distance < nearestDistance) {
                    botTarget = &networkPlayers_[slot];
                    nearestDistance = distance;
                }
            }
        }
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
        for(int slot=0;slot<(isHosting_?net::MAX_PLAYERS:1);++slot) {
            if(slot==g.ownerSlot || (slot && !networkPlayerActive_[slot])) continue;
            const auto& actor=slot?networkPlayers_[slot]:player_;
            if(!actor.alive) continue;
            if(CheckCollisionCircleRec(g.pos,g.radius,ent::GetActorHitbox(actor))) return true;
            if((slot?networkShieldActive_[slot]:shieldActive_) && game::ShieldCoversPoint(g.pos,g.radius,actor,slot?networkAim_[slot]:mw)) return true;
        }
        return false;
    });
    (void)prevExplosions;
    for (const auto& blast : explosions_) if (blast.active && !blast.damageApplied) {
        for (int slot=0; slot<(isHosting_ ? net::MAX_PLAYERS : 1); ++slot) {
            if (slot && !networkPlayerActive_[slot]) continue;
            game::BlastPlayer(blast,slot,slot ? networkPlayers_[slot] : player_,slot ? networkAim_[slot] : mw,
                slot ? networkShieldHp_[slot] : shieldHp_,slot ? networkShieldCd_[slot] : shieldCd_,
                slot ? networkShieldQuiet_[slot] : shieldNoDamageTimer_,slot ? networkShieldActive_[slot] : shieldActive_);
        }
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
        if (isHosting_ && p.active) {
            for (int slot = 1; slot < net::MAX_PLAYERS; ++slot) {
                auto& remote = networkPlayers_[slot];
                if (!networkPlayerActive_[slot] || !remote.alive ||
                    remote.hp >= params_.playerHp || Vector2Distance(remote.pos, p.pos) >= 20.0f) continue;
                remote.hp = std::min(params_.playerHp, remote.hp + p.hpAmount);
                p.active = false;
                ent::SpawnBurst(particles_, p.pos, {50, 255, 100, 255}, 10, 20, 60);
                break;
            }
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
            for (int slot=0; slot<(isHosting_ ? net::MAX_PLAYERS : 1) && p.life>0; ++slot) {
                if (slot && !networkPlayerActive_[slot]) continue;
                auto& actor = slot ? networkPlayers_[slot] : player_;
                bool hit = game::HitPlayer(p,slot,actor,slot ? networkAim_[slot] : mw,
                    slot ? networkShieldHp_[slot] : shieldHp_, slot ? networkShieldCd_[slot] : shieldCd_,
                    slot ? networkShieldQuiet_[slot] : shieldNoDamageTimer_, slot ? networkShieldActive_[slot] : shieldActive_);
                if (hit) {
                    ent::SpawnBurst(particles_,p.pos,{140,200,255,255},8,20,80);
                    if (!slot) { hitFlash_=0.12f; camShakeT_=0.14f; }
                    if (assets_.sfxHit.frameCount>0) PlaySound(assets_.sfxHit);
                }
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
    }
    int ba=0;for(const auto&b:bots_)if(b.alive)ba++;
    if (isHosting_ || isClient_) {
        if (isHosting_) {
            UpdateOnlineRespawns(dt);
            onlineGameOver_ = false;
            onlineVictory_ = false;
            BroadcastHostSnapshot(dt);
        } else {
            SendClientInput(wish, mw, wantsToShoot);
            ApplyClientSnapshot(dt);
        }
    } else {
        if(!player_.alive) scene_=Scene::GameOver;
        if(gameMode_==GameMode::Arena&&ba==0) scene_=Scene::GameOver;
    }
    Vector2 dt2{player_.pos.x+player_.size.x*0.5f,player_.pos.y+player_.size.y*0.5f};
    cam_.target=Vector2Lerp(cam_.target,dt2,1-std::exp(-8*dt));
}

void GameApp::RespawnOnlinePlayer(int slot) {
    ent::Actor& actor = slot == 0 ? player_ : networkPlayers_[slot];
    actor = {};
    actor.size = Vector2{12,14};
    actor.hp = params_.playerHp;
    actor.alive = true;
    actor.pos = currentMap_.playerSpawn;
    actor.pos.x += static_cast<float>(slot * 18);
    world::ClampToMap(currentMap_, actor.pos);
    networkShieldHp_[slot] = 100.0f;
    networkShieldCd_[slot] = 0.0f;
    networkShieldQuiet_[slot] = 0.0f;
    networkShieldActive_[slot] = false;
    networkShootCd_[slot] = 0.0f;
    networkRespawnTimer_[slot] = 0.0f;
    if (slot == 0) {
        shieldHp_ = 100.0f;
        shieldCd_ = 0.0f;
        shieldNoDamageTimer_ = 0.0f;
        shieldActive_ = false;
        InitAmmo();
    }
}

void GameApp::UpdateOnlineRespawns(float dt) {
    if (!isHosting_) return;
    for (int slot = 0; slot < net::MAX_PLAYERS; ++slot) {
        if (slot > 0 && !networkPlayerActive_[slot]) continue;
        ent::Actor& actor = slot == 0 ? player_ : networkPlayers_[slot];
        if (actor.alive) {
            networkRespawnTimer_[slot] = 0.0f;
        } else if (networkRespawnTimer_[slot] <= 0.0f) {
            networkRespawnTimer_[slot] = 3.0f;
        } else {
            networkRespawnTimer_[slot] -= dt;
            if (networkRespawnTimer_[slot] <= 0.0f) RespawnOnlinePlayer(slot);
        }
    }
}

void GameApp::SendClientInput(float wish, Vector2 aimPoint, bool wantsToShoot) {
    if (!isClient_ || !netClient_ || !netClient_->IsConnected()) return;
    net::NetPlayerInput input{};
    input.wishX = std::clamp(wish, -1.0f, 1.0f);
    input.jump = (IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_W)) ? 1 : 0;
    input.shoot = wantsToShoot ? 1 : 0;
    input.shield = shieldActive_ ? 1 : 0;
    input.dash = IsKeyDown(KEY_LEFT_SHIFT) ? 1 : 0;
    input.aimX = aimPoint.x;
    input.aimY = aimPoint.y;
    input.weaponSlot = static_cast<uint8_t>(playerWeapon_);
    input.sequence = ++netInputSequence_;
    input.posX = player_.pos.x;
    input.posY = player_.pos.y;
    input.velX = player_.vel.x;
    input.velY = player_.vel.y;
    netClient_->SendInput(input);
}

void GameApp::UpdateHostRemotePlayers(float dt) {
    if (!isHosting_ || !netHost_) return;

    std::array<bool, net::MAX_PLAYERS> seen{};
    seen[0] = true;
    networkPlayerActive_[0] = true;
    networkPlayers_[0] = player_;
    networkAim_[0] = playerAimPoint_;
    networkWeapons_[0] = static_cast<uint8_t>(playerWeapon_);
    networkShieldActive_[0] = shieldActive_;

    for (const auto& connected : netHost_->GetPlayers()) {
        const int slot = connected.slot;
        if (slot <= 0 || slot >= net::MAX_PLAYERS) continue;
        seen[slot] = true;

        ent::Actor& remote = networkPlayers_[slot];
        if (!networkPlayerActive_[slot]) {
            remote = {};
            remote.size = Vector2{12, 14};
            remote.hp = params_.playerHp;
            remote.alive = true;
            remote.pos = currentMap_.playerSpawn;
            remote.pos.x += static_cast<float>(slot * 14);
            world::ClampToMap(currentMap_, remote.pos);
            networkShieldHp_[slot] = 100.0f;
            networkShootCd_[slot] = 0.0f;
        }
        networkPlayerActive_[slot] = true;
        remote.shootCd = std::max(0.0f, remote.shootCd - dt);
        remote.hitT = std::max(0.0f, remote.hitT - dt);
        networkShootCd_[slot] = std::max(0.0f, networkShootCd_[slot] - dt);
        game::TickShield(networkShieldHp_[slot],networkShieldCd_[slot],networkShieldQuiet_[slot],dt);
        networkInputAge_[slot] += dt;
        if (connected.hasInput && connected.lastInput.sequence != networkLastSequence_[slot]) {
            networkLastSequence_[slot] = connected.lastInput.sequence; networkInputAge_[slot] = 0;
        }
        if (networkInputAge_[slot] > 0.3f) { networkShieldActive_[slot] = false; continue; }

        if (!connected.hasInput) continue;
        const net::NetPlayerInput& input = connected.lastInput;
        networkAim_[slot] = Vector2{input.aimX, input.aimY};
        networkWeapons_[slot] = std::min<uint8_t>(input.weaponSlot, game::WEAPON_COUNT - 1);
        networkShieldActive_[slot] = remote.alive && input.shield != 0 && networkShieldHp_[slot] > 0.0f && networkShieldCd_[slot] <= 0;

        // LAN clients predict their own movement. Accept normal deltas, but
        // cap large teleports so malformed/stale packets cannot leave the map.
        if (remote.alive) {
            const Vector2 reported{input.posX, input.posY};
            Vector2 delta = Vector2Subtract(reported, remote.pos);
            const float distance = Vector2Length(delta);
            const float maxCorrection = 36.0f + 720.0f * dt;
            if (distance <= maxCorrection || distance < 0.001f) {
                remote.pos = reported;
            } else {
                remote.pos = Vector2Add(remote.pos, Vector2Scale(delta, maxCorrection / distance));
            }
            remote.vel = Vector2{input.velX, input.velY};
            world::ClampToMap(currentMap_, remote.pos);
        }

        if (!remote.alive || !input.shoot || networkShieldActive_[slot] ||
            networkShootCd_[slot] > 0.0f) continue;

        const game::WeaponType weapon = static_cast<game::WeaponType>(networkWeapons_[slot]);
        const game::WeaponSpec spec = game::GetWeaponSpec(weapon, params_);
        const Vector2 center{remote.pos.x + remote.size.x * 0.5f,
                             remote.pos.y + remote.size.y * 0.5f};
        const Vector2 remoteMuzzle = ui::GetWeaponMuzzlePosition(weapon, center, networkAim_[slot]);
        Vector2 direction = Vector2Subtract(networkAim_[slot], center);
        if (Vector2LengthSqr(direction) < 0.0001f) direction = Vector2{1, 0};
        direction = Vector2Normalize(direction);

        if (weapon == game::WeaponType::Launcher) {
            const float distanceToAim = Vector2Distance(remoteMuzzle, networkAim_[slot]);
            const float speed = std::clamp(distanceToAim * 2.5f, 100.0f, 900.0f);
            ent::ShootGrenade(grenades_, remoteMuzzle, direction, speed, spec.damagePerPellet, slot);
        } else {
            for (int pellet = 0; pellet < spec.pellets; ++pellet) {
                float spread = 0.0f;
                if (spec.pellets > 1)
                    spread = static_cast<float>(GetRandomValue(-1000, 1000)) / 1000.0f * spec.spreadRad;
                ent::Shoot(projectiles_, remoteMuzzle, Vector2Rotate(direction, spread),
                           spec.projectileSpeed, spec.damagePerPellet, true, slot);
            }
        }
        networkShootCd_[slot] = spec.cooldown;
        ent::SpawnBurst(particles_, remoteMuzzle, {255, 235, 120, 255},
                        weapon == game::WeaponType::Shotgun ? 8 : 4, 20, 80);
    }

    for (int slot = 1; slot < net::MAX_PLAYERS; ++slot) {
        if (!seen[slot]) {
            networkPlayerActive_[slot] = false;
            networkShieldActive_[slot] = false;
        }
    }
}

void GameApp::BroadcastHostSnapshot(float dt) {
    if (!isHosting_ || !netHost_) return;
    netSnapshotAccumulator_ += dt;
    constexpr float snapshotInterval = 1.0f / 20.0f;
    if (netSnapshotAccumulator_ < snapshotInterval) return;
    netSnapshotAccumulator_ = std::fmod(netSnapshotAccumulator_, snapshotInterval);

    net::NetWorldSnapshot snapshot{};
    snapshot.serverTick = ++netServerTick_;
    if ((snapshot.serverTick % 40u) == 1u)
        netHost_->BroadcastGameStart(static_cast<uint8_t>(selectedMap_),
                                     static_cast<uint8_t>(selectedDifficulty_));
    snapshot.gameOver = onlineGameOver_ ? 1 : 0;
    snapshot.victory = onlineVictory_ ? 1 : 0;

    networkPlayers_[0] = player_;
    networkPlayerActive_[0] = true;
    networkAim_[0] = playerAimPoint_;
    networkWeapons_[0] = static_cast<uint8_t>(playerWeapon_);
    networkShieldActive_[0] = shieldActive_;

    snapshot.playerCount = static_cast<uint8_t>(netHost_->GetPlayerCount());
    snapshot.activePlayerMask = 1;
    for (const auto& connected : netHost_->GetPlayers()) {
        if (connected.slot > 0 && connected.slot < net::MAX_PLAYERS)
            snapshot.activePlayerMask |= static_cast<uint8_t>(1u << connected.slot);
    }
    for (int slot = 0; slot < net::MAX_PLAYERS; ++slot) {
        if ((snapshot.activePlayerMask & (1u << slot)) == 0) continue;
        const ent::Actor& actor = networkPlayers_[slot];
        auto& state = snapshot.players[slot];
        state.posX = actor.pos.x; state.posY = actor.pos.y;
        state.velX = actor.vel.x; state.velY = actor.vel.y;
        state.hp = actor.hp;
        state.alive = actor.alive ? 1 : 0;
        state.shieldActive = networkShieldActive_[slot] ? 1 : 0;
        state.shieldHp = slot ? networkShieldHp_[slot] : shieldHp_;
        state.shieldCooldown = slot ? networkShieldCd_[slot] : shieldCd_;
        state.weaponSlot = networkWeapons_[slot];
        state.aimX = networkAim_[slot].x; state.aimY = networkAim_[slot].y;
    }

    snapshot.botCount = static_cast<uint8_t>(std::min<size_t>(bots_.size(), net::MAX_NET_BOTS));
    for (int i = 0; i < snapshot.botCount; ++i) {
        const auto& actor = bots_[i];
        auto& state = snapshot.bots[i];
        state.posX = actor.pos.x; state.posY = actor.pos.y;
        state.velX = actor.vel.x; state.velY = actor.vel.y;
        state.hp = actor.hp; state.alive = actor.alive ? 1 : 0;
    }

    snapshot.projectileCount = static_cast<uint8_t>(std::min<size_t>(projectiles_.size(), net::MAX_NET_PROJECTILES));
    for (int i = 0; i < snapshot.projectileCount; ++i) {
        const auto& entity = projectiles_[i];
        auto& state = snapshot.projectiles[i];
        state.posX = entity.pos.x; state.posY = entity.pos.y;
        state.velX = entity.vel.x; state.velY = entity.vel.y;
        state.radius = entity.radius; state.life = entity.life;
        state.damage = entity.damage; state.fromPlayer = entity.fromPlayer ? 1 : 0;
    }

    snapshot.grenadeCount = static_cast<uint8_t>(std::min<size_t>(grenades_.size(), net::MAX_NET_GRENADES));
    for (int i = 0; i < snapshot.grenadeCount; ++i) {
        const auto& entity = grenades_[i];
        auto& state = snapshot.grenades[i];
        state.posX = entity.pos.x; state.posY = entity.pos.y;
        state.velX = entity.vel.x; state.velY = entity.vel.y;
        state.radius = entity.radius; state.life = entity.life;
        state.damage = entity.damage; state.active = entity.active ? 1 : 0;
    }

    snapshot.explosionCount = static_cast<uint8_t>(std::min<size_t>(explosions_.size(), net::MAX_NET_EXPLOSIONS));
    for (int i = 0; i < snapshot.explosionCount; ++i) {
        const auto& entity = explosions_[i];
        auto& state = snapshot.explosions[i];
        state.posX = entity.pos.x; state.posY = entity.pos.y;
        state.radius = entity.radius; state.life = entity.life;
        state.maxLife = entity.maxLife; state.active = entity.active ? 1 : 0;
    }

    snapshot.pickupCount = static_cast<uint8_t>(std::min<size_t>(pickups_.size(), net::MAX_NET_PICKUPS));
    for (int i = 0; i < snapshot.pickupCount; ++i) {
        const auto& entity = pickups_[i];
        auto& state = snapshot.pickups[i];
        state.posX = entity.pos.x; state.posY = entity.pos.y;
        state.radius = entity.radius; state.floatT = entity.floatT;
        state.hpAmount = entity.hpAmount; state.active = entity.active ? 1 : 0;
    }
    netHost_->BroadcastWorldSnapshot(snapshot);
}

void GameApp::ApplyClientSnapshot(float dt) {
    if (!isClient_ || !netClient_ || !netClient_->HasSnapshot()) return;
    const net::NetWorldSnapshot& snapshot = netClient_->GetLastSnapshot();
    const bool fresh = snapshot.serverTick != netLastAppliedTick_;
    const int mySlot = std::clamp<int>(netClient_->GetMySlot(), 0, net::MAX_PLAYERS - 1);

    if (fresh) {
        netLastAppliedTick_ = snapshot.serverTick;
        const auto previouslyActive = networkPlayerActive_;
        networkPlayerActive_.fill(false);
        for (int slot = 0; slot < net::MAX_PLAYERS; ++slot) {
            if ((snapshot.activePlayerMask & (1u << slot)) == 0) continue;
            const auto& state = snapshot.players[slot];
            ent::Actor& actor = networkPlayers_[slot];
            const bool wasActive = previouslyActive[slot];
            const Vector2 target{state.posX, state.posY};
            if (!wasActive || slot == mySlot) actor.pos = target;
            else actor.pos = Vector2Lerp(actor.pos, target, 1.0f - std::exp(-18.0f * dt));
            actor.vel = Vector2{state.velX, state.velY};
            actor.size = Vector2{12, 14};
            actor.hp = state.hp;
            actor.alive = state.alive != 0;
            networkPlayerActive_[slot] = true;
            networkShieldActive_[slot] = state.shieldActive != 0;
            networkShieldHp_[slot] = state.shieldHp; networkShieldCd_[slot] = state.shieldCooldown;
            networkWeapons_[slot] = std::min<uint8_t>(state.weaponSlot, game::WEAPON_COUNT - 1);
            networkAim_[slot] = Vector2{state.aimX, state.aimY};
        }

        if ((snapshot.activePlayerMask & (1u << mySlot)) != 0) {
            const auto& own = snapshot.players[mySlot];
            const Vector2 authoritative{own.posX, own.posY};
            // Host echoes the client's predicted movement. Only a large
            // correction snaps position; health/death always comes from host.
            const bool respawned = !player_.alive && own.alive != 0;
            if (respawned || Vector2Distance(player_.pos, authoritative) > 48.0f)
                player_.pos = authoritative;
            if (respawned) player_.vel = Vector2{own.velX, own.velY};
            if (own.hp < player_.hp) { hitFlash_=0.12f; camShakeT_=0.14f; }
            shieldHp_ = own.shieldHp; shieldCd_ = own.shieldCooldown; shieldActive_ = own.shieldActive != 0;
            player_.hp = own.hp;
            player_.alive = own.alive != 0;
        }

        bots_.resize(snapshot.botCount);
        for (int i = 0; i < snapshot.botCount; ++i) {
            const auto& state = snapshot.bots[i];
            auto& actor = bots_[i];
            actor.pos = Vector2{state.posX, state.posY};
            actor.vel = Vector2{state.velX, state.velY};
            actor.size = Vector2{12, 14};
            actor.hp = state.hp; actor.alive = state.alive != 0;
        }

        projectiles_.resize(snapshot.projectileCount);
        for (int i = 0; i < snapshot.projectileCount; ++i) {
            const auto& state = snapshot.projectiles[i];
            auto& entity = projectiles_[i];
            entity.pos = Vector2{state.posX, state.posY};
            entity.vel = Vector2{state.velX, state.velY};
            entity.radius = state.radius; entity.life = state.life;
            entity.damage = state.damage; entity.fromPlayer = state.fromPlayer != 0;
        }

        grenades_.resize(snapshot.grenadeCount);
        for (int i = 0; i < snapshot.grenadeCount; ++i) {
            const auto& state = snapshot.grenades[i];
            auto& entity = grenades_[i];
            entity.pos = Vector2{state.posX, state.posY};
            entity.vel = Vector2{state.velX, state.velY};
            entity.radius = state.radius; entity.life = state.life;
            entity.damage = state.damage; entity.active = state.active != 0;
        }

        explosions_.resize(snapshot.explosionCount);
        for (int i = 0; i < snapshot.explosionCount; ++i) {
            const auto& state = snapshot.explosions[i];
            auto& entity = explosions_[i];
            entity.pos = Vector2{state.posX, state.posY};
            entity.radius = state.radius; entity.life = state.life;
            entity.maxLife = state.maxLife; entity.active = state.active != 0;
        }

        pickups_.resize(snapshot.pickupCount);
        for (int i = 0; i < snapshot.pickupCount; ++i) {
            const auto& state = snapshot.pickups[i];
            auto& entity = pickups_[i];
            entity.pos = Vector2{state.posX, state.posY};
            entity.radius = state.radius; entity.floatT = state.floatT;
            entity.hpAmount = state.hpAmount; entity.active = state.active != 0;
        }
    } else {
        // Dead reckoning hides the 20 Hz snapshot cadence on a fast LAN.
        for (int slot = 0; slot < net::MAX_PLAYERS; ++slot) {
            if (slot != mySlot && networkPlayerActive_[slot])
                networkPlayers_[slot].pos = Vector2Add(
                    networkPlayers_[slot].pos, Vector2Scale(networkPlayers_[slot].vel, dt));
        }
        for (auto& bot : bots_) bot.pos = Vector2Add(bot.pos, Vector2Scale(bot.vel, dt));
        for (auto& projectile : projectiles_) {
            projectile.pos = Vector2Add(projectile.pos, Vector2Scale(projectile.vel, dt));
            projectile.life -= dt;
        }
        for (auto& grenade : grenades_) {
            grenade.pos = Vector2Add(grenade.pos, Vector2Scale(grenade.vel, dt));
            grenade.vel.y += 420.0f * dt;
            grenade.life -= dt;
        }
        for (auto& explosion : explosions_) explosion.life -= dt;
        for (auto& pickup : pickups_) pickup.floatT += dt;
    }

    onlineGameOver_ = snapshot.gameOver != 0;
    onlineVictory_ = snapshot.victory != 0;
}
}  // namespace ac::app
