#include "objvisual.h"

#include <algorithm>
#include <Tempest/Log>

#include "graphics/mesh/protomesh.h"

#include "world/world.h"
#include "game/serialize.h"
#include "graphics/mesh/pose.h"
#include "graphics/mesh/skeleton.h"
#include "utils/fileext.h"

ObjVisual::ObjVisual() {
  }

ObjVisual::ObjVisual(ObjVisual&& other) {
  setType(other.type);
  other.type = M_None;

  switch(type) {
    case M_None:
      break;
    case M_Mdl:
      mdl = std::move(other.mdl);
      break;
    case M_Mesh:
      mesh = std::move(other.mesh);
    case M_Pfx:
      pfx = std::move(other.pfx);
      break;
    case M_Bundle:
      bundle = std::move(other.bundle);
      break;
    }
  }

ObjVisual& ObjVisual::operator =(ObjVisual&& other) {
  if(this==&other)
    return *this;
  setType(other.type);
  other.type = M_None;

  switch(type) {
    case M_None:
      break;
    case M_Mdl:
      mdl = std::move(other.mdl);
      break;
    case M_Mesh:
      mesh = std::move(other.mesh);
    case M_Pfx:
      pfx = std::move(other.pfx);
      break;
    case M_Bundle:
      bundle = std::move(other.bundle);
      break;
    }
  return *this;
  }

ObjVisual::~ObjVisual() {
  cleanup();
  }

void ObjVisual::save(Serialize& fout, const Interactive& mob) const {
  if(type==M_Mdl)
    return mdl.view.save(fout,mob);
  }

void ObjVisual::load(Serialize& fin, Interactive& mob) {
  if(type==M_Mdl)
    return mdl.view.load(fin,mob);
  }

void ObjVisual::cleanup() {
  switch(type) {
    case M_None:
      break;
    case M_Mdl:
      mdl.~Mdl();
      break;
    case M_Mesh:
      mesh.~Mesh();
      break;
    case M_Pfx:
      pfx.~PfxEmitter();
      break;
    case M_Bundle:
      bundle.~VobBundle();
      break;
    }
  type = M_None;
  }

void ObjVisual::setType(Type t) {
  if(t==type)
    return;
  cleanup();
  switch(t) {
    case M_None:
      break;
    case M_Mdl:
      new(&mdl) Mdl();
      break;
    case M_Mesh:
      new (&mesh) Mesh();
      break;
    case M_Pfx:
      new (&pfx) PfxEmitter();
      break;
    case M_Bundle:
      new(&bundle) VobBundle();
      break;
    }
  type = t;
  }

void ObjVisual::setVisual(const zenkit::IItem& hitem, World& world, bool staticDraw) {
  cleanup();

  if(FileExt::hasExt(hitem.visual,"ZEN")) {
    setType(M_Bundle);
    bundle = VobBundle(world,hitem.visual,(staticDraw ? Vob::Static : Vob::None));
    } else {
    setType(M_Mesh);
    mesh.view = world.addView(hitem);
    }
  }

void ObjVisual::setVisual(const zenkit::VirtualObject& vob, World& world, bool staticDraw) {
  cleanup();

  const bool       enableCollision = vob.cd_dynamic;    // collide with player
  std::string_view visName         = vob.visual->name;  // *.PFX; *.TGA; *.3DS; *.MDS; *.ASC; *.MMS

  if(visName.empty())
    return;

  // NOTE: .ZEN / M_Bundle is unused only by items - just assert it for now
  assert(!FileExt::hasExt(visName,"ZEN"));

  switch (vob.visual->type) {
    case zenkit::VisualType::MESH:
    case zenkit::VisualType::MULTI_RESOLUTION_MESH: {
      auto view = Resources::loadMesh(visName);
      if(!view)
        return;
      setType(M_Mesh);
      mesh.proto = view;
      mesh.staticDraw = staticDraw;
      mesh.wind       = vob.anim_mode;
      mesh.strength   = vob.anim_strength;
      if(vob.show_visual) {
        mesh.view = world.addStaticView(view,staticDraw);
        mesh.view.setWind(vob.anim_mode,vob.anim_strength);
        }

      const bool windy = (vob.anim_mode!=zenkit::AnimationType::NONE && vob.anim_strength>0);
      if(vob.show_visual && enableCollision && !windy) {
        mesh.physic = PhysicMesh(*view,*world.physic(),false);
        }
      break;
      }
    case zenkit::VisualType::MODEL:
    case zenkit::VisualType::MORPH_MESH:{
      // *.MDS; *.ASC; *.MMS
      auto visual = std::string(visName);
      FileExt::exchangeExt(visual,"ASC","MDL");

      auto view = Resources::loadMesh(visual);
      if(!view)
        return;
      setType(M_Mdl);
      mdl.proto = view;
      mdl.shown      = vob.show_visual;
      mdl.staticMesh = (view->skeleton == nullptr || view->skeleton->animation() == nullptr) && enableCollision;
      mdl.view.setYTranslationEnable(false);
      mdl.view.setVisual(view->skeleton.get());

      if(vob.show_visual) {
        if(mdl.staticMesh)
          mdl.view.setVisualBody(world,world.addStaticView(view,true)); else
          mdl.view.setVisualBody(world,world.addView(view));
        }

      if(vob.show_visual && enableCollision) {
        mdl.physic = PhysicMesh(*view,*world.physic(),true);
        mdl.physic.setSkeleton(view->skeleton.get());
        }
      break;
      }
    case zenkit::VisualType::DECAL: {
      // *.TGA
      if(vob.sprite_camera_facing_mode!=zenkit::SpriteAlignment::NONE) {
        setType(M_Pfx);
        pfx = world.addPfxView(vob);
        pfx.setActive(true);
        pfx.setLooped(true);
        }
      else if(auto decal = dynamic_cast<const zenkit::VisualDecal*>(vob.visual.get())) {
        setType(M_Mesh);
        mesh.view = world.addDecalView(*decal);
        }
      break;
      }
    case zenkit::VisualType::PARTICLE_EFFECT: {
      // *.PFX
      setType(M_Pfx);
      pfx = world.addPfxView(vob);
      pfx.setActive(true);
      pfx.setLooped(true);
      break;
      }
    case zenkit::VisualType::AI_CAMERA:
    case zenkit::VisualType::UNKNOWN:
      break;
    }
  }

void ObjVisual::setObjMatrix(const Tempest::Matrix4x4& obj) {
  switch(type) {
    case M_None:
      break;
    case M_Mdl:
      mdl.view.setObjMatrix(obj,true);
      mdl.physic.setObjMatrix(obj);
      break;
    case M_Mesh:
      mesh.view.setObjMatrix(obj);
      mesh.physic.setObjMatrix(obj);
      break;
    case M_Pfx:
      pfx.setObjMatrix(obj);
      break;
    case M_Bundle:
      bundle.setObjMatrix(obj);
      break;
    }
  }

void ObjVisual::setSlotItem(MeshObjects::Mesh&& itm, std::string_view slot) {
  if(type==M_Mdl)
    mdl.view.setSlotItem(std::move(itm), slot);
  }

void ObjVisual::startMorph(World& world, const Tempest::Matrix4x4& obj, std::string_view animation) {
  if(type!=M_Mdl || mdl.proto==nullptr || !FileExt::hasExt(mdl.proto->fname,"MMB"))
    return;

  // Do not replace moving visuals with a fixed collision shape.
  const auto* base = Resources::loadMesh(mdl.proto->fname);
  if(base==nullptr || std::none_of(base->morph.begin(),base->morph.end(),[&](const auto& a) {
    return a.name==animation && a.numFrames==1;
    }))
    return;

  const auto* pose = Resources::morphPose(base->fname,animation);
  if(pose==nullptr || pose==mdl.proto)
    return;
  mdl.proto = pose;
  if(mdl.shown) {
    mdl.view.setVisualBody(world,world.addView(pose));
    mdl.view.setObjMatrix(obj,true);
    }
  if(!mdl.physic.isEmpty()) {
    mdl.physic = PhysicMesh(*pose,*world.physic(),true);
    mdl.physic.setObjMatrix(obj);
    }
  }

bool ObjVisual::setShown(bool show, bool collide, World& world, const Tempest::Matrix4x4& obj) {
  if(type==M_Mesh && mesh.proto!=nullptr) {
    if(!show) {
      mesh.view = MeshObjects::Mesh();
      } else if(mesh.view.isEmpty()) {
      mesh.view = world.addStaticView(mesh.proto, mesh.staticDraw);
      mesh.view.setWind(mesh.wind, mesh.strength);
      mesh.view.setObjMatrix(obj);
      }
    if(!collide) {
      mesh.physic = PhysicMesh();
      } else if(mesh.physic.isEmpty()) {
      mesh.physic = PhysicMesh(*mesh.proto, *world.physic(), false);
      mesh.physic.setObjMatrix(obj);
      }
    return true;
    }
  if(type==M_Mdl && mdl.proto!=nullptr) {
    if(!show && mdl.shown) {
      mdl.view.setVisualBody(world, MeshObjects::Mesh());
      } else if(show && !mdl.shown) {
      if(mdl.staticMesh)
        mdl.view.setVisualBody(world, world.addStaticView(mdl.proto, true));
      else
        mdl.view.setVisualBody(world, world.addView(mdl.proto));
      mdl.view.setObjMatrix(obj, true);
      }
    mdl.shown = show;
    if(!collide) {
      mdl.physic = PhysicMesh();
      } else if(mdl.physic.isEmpty()) {
      mdl.physic = PhysicMesh(*mdl.proto, *world.physic(), true);
      mdl.physic.setSkeleton(mdl.proto->skeleton.get());
      mdl.physic.setObjMatrix(obj);
      }
    return true;
    }
  return false;
  }

void ObjVisual::setInteractive(Interactive* it) {
  switch(type) {
    case M_None:
    case M_Pfx:
      break;
    case M_Mdl:
      mdl.physic.setInteractive(it);
      break;
    case M_Mesh:
      mesh.physic.setInteractive(it);
      break;
    case M_Bundle:
      //bundle.setObjMatrix(obj);
      break;
    }
  }

const Animation::Sequence* ObjVisual::startAnimAndGet(std::string_view name, uint64_t tickCount, bool force) {
  if(type==M_Mdl) {
    return mdl.view.startAnimAndGet(name,tickCount,force);
    }
  return nullptr;
  }

bool ObjVisual::hasAnim(std::string_view name) const {
  if(type==M_Mdl)
    return mdl.view.hasAnim(name);
  return false;
  }

bool ObjVisual::updateAnimation(Npc* npc, Interactive* mobsi, World& world, uint64_t dt, bool force) {
  if(type==M_Mdl) {
    bool ret = mdl.view.updateAnimation(npc,mobsi,world,dt,force);
    if(ret)
      mdl.view.syncAttaches();
    return ret;
    }
  return false;
  }

void ObjVisual::processLayers(World& world) {
  if(type==M_Mdl) {
    mdl.view.processLayers(world);
    }
  }

void ObjVisual::syncPhysics() {
  if(type==M_Mdl)
    mdl.physic.setPose(mdl.view.pose());
  if(type==M_Mesh)
    ;//mesh.physic.setObjMatrix(mesh.view.);
  }

const ProtoMesh* ObjVisual::protoMesh() const {
  if(type==M_Mdl)
    return mdl.proto;
  if(type==M_Mesh)
    return mesh.proto;
  return nullptr;
  }

const Tempest::Matrix4x4& ObjVisual::bone(size_t i) const {
  if(type==M_Mdl)
    return mdl.view.pose().bone(i);
  static const Tempest::Matrix4x4 m;
  return m;
  }
