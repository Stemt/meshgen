#define NOB_IMPLEMENTATION
#include "nob.h"

#define NHL_APP_INTERFACE
#include "nhl.h"

#include <raylib.h>
#include <raymath.h>

typedef Vector3 Vec3;
#define vec3(...) ((Vec3){ __VA_ARGS__ })

float lerp(float v0, float v1, float t) {
  return (1 - t) * v0 + t * v1;
}

Vec3 vec3_lerp(Vec3 v0, Vec3 v1, float t){
  return Vector3Add(Vector3Scale(v0, (1-t)), Vector3Scale(v1, t));
}

Vec3 vec3_vec3_scale(Vec3 self, Vec3 scale){
  self.x *= scale.x;
  self.y *= scale.y;
  self.z *= scale.z;
  return self;
}

float bez2(float v0, float v1, float v2, float t){
  return (1.0-t)*((1-t)*v0 + t*v1) + t*((1-t)*v1+t*v2);
}

Vec3 vec3_bez2(Vec3 v0, Vec3 v1, Vec3 v2, float t){
  return Vector3Add(Vector3Scale(Vector3Add(Vector3Scale(v0,(1-t)), Vector3Scale(v1,t)),(1.0-t)), 
    Vector3Scale((Vector3Add(Vector3Scale(v1,(1-t)),Vector3Scale(v2,t))),t));
}

typedef struct{
  Vec3* items;
  size_t count;
  size_t capacity;
} Points;

void points_copy(Points* dst, Points* src){
  dst->count = 0;
  da_foreach(Vec3, p, src){
    da_append(dst, *p);
  }
}

void points_translate(Points* dst, Points* src, Vec3 delta){
  if(dst->count < src->count){
    dst->count = 0;
    da_append_many(dst, src->items, src->count);
  }
  
  for(size_t i = 0; i < src->count; ++i){
    dst->items[i] = Vector3Add(src->items[i], delta);
  }
}

void points_rotate(Points* dst, Points* src, Vec3 center, Vec3 axis, float angle){
  if(dst->count < src->count){
    dst->count = 0;
    da_append_many(dst, src->items, src->count);
  }
  
  for(size_t i = 0; i < src->count; ++i){
    dst->items[i] = Vector3Add(Vector3RotateByAxisAngle(Vector3Subtract(src->items[i], center), axis, angle),center);
  }
}

void points_scale(Points* dst, Points* src, Vec3 center, float scale){
  if(dst->count < src->count){
    dst->count = 0;
    da_append_many(dst, src->items, src->count);
  }
  
  for(size_t i = 0; i < src->count; ++i){
    dst->items[i] = Vector3Add(Vector3Scale(Vector3Subtract(src->items[i], center), scale),center);
  }
}

typedef struct{
  Vec3 p[3];
} QSpline;

#define qspline(v0,v1,v2) ((QSpline){.p={v0,v1,v2}})

QSpline qspline_translate(QSpline self, Vec3 delta){
  for(size_t i = 0; i < 3; ++i){
    self.p[i] = Vector3Add(self.p[i], delta);
  }
  return self;
}

QSpline qspline_rotate(QSpline self, Vec3 center, Vec3 axis, float angle){
  for(size_t i = 0; i < 3; ++i){
    self.p[i] = Vector3Add(Vector3RotateByAxisAngle(Vector3Subtract(self.p[i], center), axis, angle),center);
  }
  return self;
}

QSpline qspline_scale(QSpline self, Vec3 center, float scale){
  for(size_t i = 0; i < 3; ++i){
    self.p[i] = Vector3Add(Vector3Scale(Vector3Subtract(self.p[i], center), scale),center);
  } return self;
}

QSpline qspline_vec3_scale(QSpline self, Vec3 center, Vec3 scale){
  for(size_t i = 0; i < 3; ++i){
    self.p[i] = Vector3Add(vec3_vec3_scale(Vector3Subtract(self.p[i], center), scale),center);
  }
  return self;
}

QSpline qspline_reflect(QSpline self, Vec3 center, Vec3 normal){
  for(size_t i = 0; i < 3; ++i){
    self.p[i] = Vector3Add(Vector3Reflect(Vector3Subtract(self.p[i], center), normal), center);
  }
  return self;
}

QSpline qspline_lerp(QSpline b0, QSpline b1, float t){
  QSpline res = {0};
  for(size_t i = 0; i < 3; ++i){
    res.p[i] = vec3_lerp(b0.p[i], b1.p[i], t);
  }
  return res;
}

QSpline qspline_bez2(QSpline b0, QSpline b1, QSpline b2, float t){
  QSpline res = {0};
  for(size_t i = 0; i < 3; ++i){
    res.p[i] = vec3_bez2(b0.p[i], b1.p[i], b2.p[i], t);
  }
  return res;
}

typedef struct{
  struct{
    Vec3* items;
    size_t count;
    size_t capacity;
  } vertices;
  Vector3 symmetry;
} MeshBuilder;

void mb_reset(MeshBuilder* self){
  self->vertices.count = 0;
}

void mb_append_triangle(MeshBuilder* self, Vec3 v1, Vec3 v2, Vec3 v3){
  da_append(&self->vertices, v1);
  da_append(&self->vertices, v2);
  da_append(&self->vertices, v3);

  da_append(&self->vertices, v1);
  da_append(&self->vertices, v3);
  da_append(&self->vertices, v2);

  if(self->symmetry.x != 0.0f
      || self->symmetry.y != 0.0f
      || self->symmetry.y != 0.0f
  ){
    da_append(&self->vertices, Vector3Reflect(v1, self->symmetry));
    da_append(&self->vertices, Vector3Reflect(v2, self->symmetry));
    da_append(&self->vertices, Vector3Reflect(v3, self->symmetry));

    da_append(&self->vertices, Vector3Reflect(v1, self->symmetry));
    da_append(&self->vertices, Vector3Reflect(v3, self->symmetry));
    da_append(&self->vertices, Vector3Reflect(v2, self->symmetry));
  }
}

void mb_append_plane(MeshBuilder* self,
    Vec3 v1,
    Vec3 v2,
    Vec3 v3,
    Vec3 v4
){
  mb_append_triangle(self, v1, v2, v3);
  mb_append_triangle(self, v1, v3, v4);
}

void mb_append_qspline_strip(MeshBuilder* self, QSpline left, QSpline right){
  float dt = 0.1f;
  for(float t  = 0.0f; t < 1.0f; t+=dt){
    mb_append_plane(self, 
        vec3_bez2(left.p[0],left.p[1],left.p[2],t),
        vec3_bez2(right.p[0],right.p[1],right.p[2],t),
        vec3_bez2(right.p[0],right.p[1],right.p[2],t+dt),
        vec3_bez2(left.p[0],left.p[1],left.p[2],t+dt));
  }
}

void mb_append_qspline_surface(MeshBuilder* self, QSpline b0, QSpline b1, QSpline b2){

  float dt = 0.1f;
  for(float t = 0; t < 1.0f; t+=dt){
    QSpline bt0 = qspline_bez2(b0, b1, b2, t);
    QSpline bt1 = qspline_bez2(b0, b1, b2, t+dt);
    mb_append_qspline_strip(self, bt0, bt1);
  }
}

Mesh mb_upload(MeshBuilder* self){
  struct{
    float* items;
    size_t count;
    size_t capacity;
  } verts = {0};

  da_foreach(Vec3, vert, &self->vertices){
    da_append(&verts, vert->x);
    da_append(&verts, vert->y);
    da_append(&verts, vert->z);
  }

  Mesh mesh = {
    .vertices = verts.items,
    .vertexCount = self->vertices.count,
  };

  UploadMesh(&mesh, true);
  return mesh;
}

void mb_draw(MeshBuilder* self){
  for(size_t i = 0; i < self->vertices.count; i+=3){
    DrawTriangle3D(
        self->vertices.items[i],
        self->vertices.items[i+1],
        self->vertices.items[i+2],
        GREEN);
  }
}

typedef struct{
  MeshBuilder mb;
  Camera3D cam;
  Model model;
  char pad[1024];
} App;

void build_model(App* app){
  MeshBuilder* mb = &app->mb;
  mb_reset(mb);  

  mb->symmetry = vec3(1,0,0);

  QSpline base = qspline(
      vec3(0,0,0),
      vec3(0,1,2),
      vec3(0,2,0));
  
  base = qspline_translate(base, vec3(0,0,3));

  QSpline nose_tip[3];
  nose_tip[0] = base;
  nose_tip[1] = qspline_translate(nose_tip[0], vec3(0.5,0,0));
  nose_tip[2] = qspline_rotate(nose_tip[1], nose_tip[1].p[0], vec3(0,1,0), 45*DEG2RAD);

  mb_append_qspline_surface(mb, 
      nose_tip[0],
      nose_tip[1],
      nose_tip[2]);
  
  QSpline nose_side[3];
  nose_side[0] = nose_tip[2];
  nose_side[1] = qspline_rotate(nose_side[0], nose_side[0].p[0], vec3(0,1,0), 45*DEG2RAD);
  nose_side[2] = qspline_translate(nose_side[1], vec3(0,0,-5));
  nose_side[2] = qspline_vec3_scale(nose_side[2], nose_side[2].p[0], vec3(0.6,1.8,1));
  nose_side[2] = qspline_translate(nose_side[2], vec3(0.8,0,0));
  nose_side[2] = qspline_rotate(nose_side[2], nose_side[2].p[0], vec3(1,0,0), 20*DEG2RAD);
  
  mb_append_qspline_surface(mb, 
      nose_side[0],
      nose_side[1],
      nose_side[2]);

  QSpline loc_side[3];
  loc_side[0] = nose_side[2];
  loc_side[1] = qspline_rotate(loc_side[0], loc_side[0].p[0], vec3(1,0,0), -20*DEG2RAD);
  loc_side[1] = qspline_translate(loc_side[1], vec3(0,0,-1));
  loc_side[2] = qspline_translate(loc_side[1], vec3(0,0,-5));

  mb_append_qspline_surface(mb,
      loc_side[0],
      loc_side[1],
      loc_side[2]);
  
  mb->symmetry = vec3();
  QSpline roof[3];
  roof[0] = qspline(loc_side[0].p[2], loc_side[1].p[2], loc_side[2].p[2]);
  roof[1] = qspline_rotate(roof[0], vec3(0,1,0), vec3(0,0,1), 30*DEG2RAD);
  roof[1] = qspline_scale(roof[1], vec3(), 1.2);
  //roof[2] = qspline_rotate(roof[0], vec3(), vec3(0,0,1), 10*DEG2RAD);
  roof[2] = qspline_reflect(roof[0], vec3(), vec3(1,0,0));
  roof[1].p[0].y *= 0.8;
  mb_append_qspline_surface(mb, roof[2], roof[1], roof[0]);
  //mb_append_qspline_strip(mb, roof[1], roof[0]);
  
  QSpline wind_screen[3];
  wind_screen[0] = qspline(roof[0].p[0],roof[1].p[0],roof[2].p[0]);
  wind_screen[2] = qspline(nose_tip[2].p[2], nose_tip[0].p[2], 
      Vector3Reflect(nose_tip[2].p[2], vec3(1,0,0)));
  wind_screen[1] = qspline_lerp(wind_screen[0], wind_screen[2], 0.5);
  wind_screen[1].p[1].y *= 1.3;
  mb_append_qspline_surface(mb, wind_screen[0], wind_screen[1], wind_screen[2]);

  app->model = LoadModelFromMesh(mb_upload(mb));

}

void* nhl_init(int argc, char **argv){
  App* app = calloc(1,sizeof(App));

  SetConfigFlags(FLAG_WINDOW_RESIZABLE|FLAG_WINDOW_TOPMOST);
  InitWindow(800, 600, "Model Gen");
  SetTargetFPS(60);
  SetExitKey(KEY_GRAVE);
  app->cam.fovy = 90.0f;
  app->cam.position = vec3(5,5,5);
  app->cam.target = vec3(0,0,0);
  app->cam.projection = CAMERA_PERSPECTIVE;
  app->cam.up = vec3(0,1,0);
  
  build_model(app);

  return app;
}

bool nhl_update(void* ctx){
  App* app = ctx;
  if(IsCursorHidden()){
    UpdateCamera(&app->cam, CAMERA_THIRD_PERSON);
    if(IsKeyPressed(KEY_ESCAPE)){
      EnableCursor();
    }
  }else if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)){
    DisableCursor();
  }
  BeginDrawing();
    ClearBackground(DARKGRAY);
    BeginMode3D(app->cam);
      DrawGrid(16, 1.0f);
      //mb_draw(&app->mb);
      DrawModelWires(app->model, vec3(), 1.0, GREEN);
    EndMode3D();
  EndDrawing();
  nob_temp_reset();
  return !WindowShouldClose();
}

void nhl_pre_reload(void* ctx){
  
}

void nhl_post_reload(void* ctx){
  App* app = ctx;
  build_model(app);
}

void nhl_destroy(void* ctx){

}

