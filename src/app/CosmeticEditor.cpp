#include "app/CosmeticEditor.h"
#include "render/Cosmetics.h"
#include "render/Assets.h"
#include <algorithm>
namespace ac::app {
static constexpr Color Palette[]={BLANK,WHITE,BLACK,{60,210,130,255},{20,40,30,255},SKYBLUE,BLUE,RED,ORANGE,YELLOW,PURPLE,GRAY};
void CosmeticEditor::Remember() { if(undo_.size()>=32) undo_.erase(undo_.begin()); undo_.push_back(pixels_); }
void CosmeticEditor::Open() { selected_=0; Load(); }
void CosmeticEditor::Load() {
    pixels_.fill(BLANK); undo_.clear(); stroke_=false;
    auto file=UserDataDir()/"cosmetics"/render::CosmeticNames[selected_];
    if(!std::filesystem::exists(file)) file=std::filesystem::path("assets/cosmetics")/render::CosmeticNames[selected_];
    Texture2D texture=render::LoadCosmetic(file,selected_?32:16,16);
    bool generated=false;
    if(!texture.id && !selected_) { texture=render::MakeDudeTexture(Palette[3],Palette[4]); generated=true; }
    if(texture.id) {
        Image img=LoadImageFromTexture(texture); Color* data=LoadImageColors(img);
        if(data) { std::copy_n(data,(selected_?32:16)*16,pixels_.begin()); UnloadImageColors(data); }
        UnloadImage(img); UnloadTexture(texture);
    } else if(selected_) {
        // Capture the existing code-drawn weapon as the editable starting sprite.
        RenderTexture2D target=LoadRenderTexture(32,16);
        BeginTextureMode(target); ClearBackground(BLANK);
        ui::DrawWeaponWorld(static_cast<game::WeaponType>(selected_-1),{8,8},{100,8}); EndTextureMode();
        Image img=LoadImageFromTexture(target.texture); ImageFlipVertical(&img);
        Color* data=LoadImageColors(img); if(data) { std::copy_n(data,512,pixels_.begin()); UnloadImageColors(data); }
        UnloadImage(img); UnloadRenderTexture(target);
    }
    (void)generated;
    message_="Arrastra un PNG valido aqui";
}
bool CosmeticEditor::Update(float dt,const ui::UIContext& context) {
    publication_.Poll();
    if(releaseView_) {
        if(ui::UpdateButton(back_,context,false,dt)||IsKeyPressed(KEY_ESCAPE)) releaseView_=false;
        if(publication_.state!=1) {
            if(ui::UpdateButton(includePng_,context,false,dt)) {
                auto dest=std::filesystem::path(ARENA_SOURCE_DIR)/"assets/cosmetics";
                std::error_code ec; std::filesystem::create_directories(dest,ec);
                for(int i=0;i<5 && !ec;++i) {
                    auto source=UserDataDir()/"cosmetics"/render::CosmeticNames[i];
                    auto validated=render::LoadCosmetic(source,i?32:16,16);
                    if(validated.id) { UnloadTexture(validated); std::filesystem::copy_file(source,dest/render::CosmeticNames[i],std::filesystem::copy_options::overwrite_existing,ec); }
                }
                message_=ec?"Error copiando PNG al proyecto":"PNG incluidos en assets/cosmetics";
            }
            if(ui::UpdateButton(package_,context,false,dt) && publication_.Start(false)) publishing_=false;
            if(ui::UpdateButton(publish_,context,false,dt) && publication_.Start(true)) publishing_=true;
        }
        return false;
    }
    if(ui::UpdateButton(release_,context,false,dt)) { releaseView_=true; return false; }
    if(ui::UpdateButton(back_,context,false,dt)||IsKeyPressed(KEY_ESCAPE)) return true;
    if(ui::UpdateButton(previous_,context,false,dt)) { selected_=(selected_+4)%5; Load(); }
    if(ui::UpdateButton(next_,context,false,dt)) { selected_=(selected_+1)%5; Load(); }
    if(ui::UpdateButton(undoButton_,context,false,dt) || (IsKeyDown(KEY_LEFT_CONTROL)&&IsKeyPressed(KEY_Z))) {
        if(!undo_.empty()) { pixels_=undo_.back(); undo_.pop_back(); }
    }
    int width=selected_?32:16;
    if(IsFileDropped()) {
        auto files=LoadDroppedFiles();
        if(files.count) {
            Texture2D texture=render::LoadCosmetic(files.paths[0],width,16);
            if(texture.id) {
                Remember(); Image img=LoadImageFromTexture(texture); Color* data=LoadImageColors(img);
                if(data) { std::copy_n(data,width*16,pixels_.begin()); UnloadImageColors(data); }
                UnloadImage(img); UnloadTexture(texture); message_="PNG importado; pulsa Guardar";
            } else message_="PNG invalido: tamano o dimensiones";
        }
        UnloadDroppedFiles(files);
    }
    float cell=selected_?6.0f:8.0f;
    Rectangle grid{8,36,width*cell,16*cell};
    bool paint=IsMouseButtonDown(MOUSE_BUTTON_LEFT)||IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    if(paint && CheckCollisionPointRec(context.mouse,grid)) {
        if(!stroke_) { Remember(); stroke_=true; }
        int x=(int)((context.mouse.x-grid.x)/cell), y=(int)((context.mouse.y-grid.y)/cell);
        pixels_[y*width+x]=IsMouseButtonDown(MOUSE_BUTTON_RIGHT)?BLANK:Palette[color_];
    }
    if(!paint) stroke_=false;
    for(int i=0;i<12;++i) if(context.mousePressed && CheckCollisionPointRec(context.mouse,{240.0f+(i%4)*18,32.0f+(i/4)*18,16,16})) color_=i;
    if(ui::UpdateButton(save_,context,false,dt)) {
        auto dir=UserDataDir()/"cosmetics"; std::error_code ec; std::filesystem::create_directories(dir,ec);
        Image img{pixels_.data(),width,16,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        bool ok=!ec && ExportImage(img,(dir/render::CosmeticNames[selected_]).string().c_str());
        message_=ok?"Guardado; se aplica al volver":"No se pudo guardar el PNG";
    }
    return false;
}
void CosmeticEditor::Draw() {
    ClearBackground({14,17,26,255});
    if(releaseView_) {
        render::DrawTextShadow("PUBLICACION ADMIN",72,10,14,RAYWHITE);
        render::DrawTextShadow("El ZIP siempre excluye herramientas Admin",35,32,10,SKYBLUE);
        ui::DrawButton(includePng_,false); ui::DrawButton(package_,false); ui::DrawButton(publish_,false); ui::DrawButton(back_,false);
        const char* status=publication_.state==1?(publishing_?"Solicitando publicacion...":"Compilando y comprobando..."):publication_.state==2?(publishing_?"Solicitud enviada; revisa Actions":"ZIP listo en release_output"):publication_.state==3?"Error: revisa publish.log":"Configura repo, login y tag";
        render::DrawTextShadow(status,14,139,10,publication_.state==3?ORANGE:SKYBLUE);
        render::DrawTextShadow("Detalles: publish.log",8,169,10,GRAY);
        return;
    }
    ui::DrawButton(release_,false);
    render::DrawTextShadow(render::CosmeticNames[selected_],43,10,12,RAYWHITE);
    ui::DrawButton(previous_,false); ui::DrawButton(next_,false);
    int width=selected_?32:16; int cell=selected_?6:8;
    for(int y=0;y<16;++y) for(int x=0;x<width;++x) {
        DrawRectangle(8+x*cell,36+y*cell,cell,cell,((x+y)%2)?Color{50,54,64,255}:Color{35,39,48,255});
        DrawRectangle(8+x*cell,36+y*cell,cell,cell,pixels_[y*width+x]);
        DrawRectangleLines(8+x*cell,36+y*cell,cell,cell,{90,90,100,70});
    }
    if(selected_) {
        render::DrawTextShadow("Pivote (8,8); disparo sin cambios",8,137,10,GRAY);
        DrawRectangleLines(8+8*cell,36+8*cell,cell,cell,ORANGE);
    }
    for(int i=0;i<12;++i) {
        Rectangle r{240.0f+(i%4)*18,32.0f+(i/4)*18,16,16};
        DrawRectangleRec(r,i==0?Color{60,60,60,255}:Palette[i]); DrawRectangleLinesEx(r,color_==i?2.0f:1.0f,color_==i?YELLOW:GRAY);
        if(!i) render::DrawTextShadow("X",(int)r.x+5,(int)r.y+3,10,RAYWHITE);
    }
    render::DrawTextShadow("Pinta / borra",236,87,10,GRAY);
    ui::DrawButton(save_,false); ui::DrawButton(undoButton_,false); ui::DrawButton(back_,false);
    render::DrawTextShadow(message_.substr(0,36).c_str(),6,169,10,SKYBLUE);
}
}
