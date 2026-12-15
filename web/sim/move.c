// Fixed-tick player motion. Y up, metres, feet at position. Movement never
// consults the visual mesh, cosmetic bodies or which texture pages are resident.
typedef struct { float x, y, z; } Vec;
typedef struct { Vec lo, hi; } Box;
typedef struct { Vec pos, vel; float floor, duck; } Player;
typedef struct {
    float speed, crouch, accel, air, friction, stop, gravity, jump;
    float side_cap, side_accel, steering, limit, step;
    int queue, autojump;
} Tuning;
static Tuning p;
static Player s;
static Box boxes[512];
static int count, queued, held;
static const float dt = 1.0f / 128, radius = .33f;
static float min(float a, float b) { return a < b ? a : b; }
static float max(float a, float b) { return a > b ? a : b; }
void configure(float speed,float crouch,float accel,float air,float friction,float stop,
               float gravity,float jump,float cap,float side,float steering,float limit,
               float step,int queue,int autojump) {
    p = (Tuning){speed,crouch,accel,air,friction,stop,gravity,jump,cap,side,steering,limit,step,queue,autojump};
    queued=0;
}
Player *spawn(float x,float y,float z) {
    s=(Player){.pos={x,y,z}};
    queued=held=0;
    return &s;
}
// Input replay also needs the jump edge and buffered press. Keep the
// original eight-float movement state stable for existing consumers.
int jump_state(void) { return (queued<<1) | (held!=0); }
void restore_jump(int state) {
    held=state&1;
    queued=state>>1;
}
void clear_boxes(void) { count=0; }
int add_box(float x,float y,float z,float w,float h,float d) {
    if (count>=512 || w<=0 || h<=0 || d<=0) return 0;
    boxes[count++]=(Box){{x-w/2,y-h/2,z-d/2},{x+w/2,y+h/2,z+d/2}};
    return 1;
}
static int overlap(Box b, Vec a) {
    return a.x+radius>b.lo.x+.00001f && a.x-radius<b.hi.x-.00001f &&
           a.z+radius>b.lo.z+.00001f && a.z-radius<b.hi.z-.00001f;
}
static int blocked(Vec a,float height) {
    for(int i=0;i<count;i++) {
        Box b=boxes[i];
        if(overlap(b,a) && a.y < b.hi.y-.00001f && a.y+height > b.lo.y+.00001f) return 1;
    }
    return 0;
}
static void lateral(int xaxis,float h) {
    float *v=xaxis?&s.vel.x:&s.vel.z;
    if(*v==0) return;
    Vec a=s.pos;
    float *component=xaxis?&a.x:&a.z;
    *component+=*v*dt;
    for(int i=0;i<count;i++){
        Box b=boxes[i];
        if(!overlap(b,a) || a.y>=b.hi.y-.00001f || a.y+h<=b.lo.y+.00001f) continue;
        Vec step={a.x,b.hi.y,a.z};
        if(s.floor && step.y-s.pos.y<=p.step && !blocked(step,h) &&
           !blocked(s.pos,h+step.y-s.pos.y)) {
            a=step;
            continue;
        }
        float edge=*v>0 ? (xaxis?b.lo.x:b.lo.z)-radius : (xaxis?b.hi.x:b.hi.z)+radius;
        *component=edge;
        *v=0;
        break;
    }
    s.pos=a;
}
static float speed(void) { return __builtin_sqrtf(s.vel.x*s.vel.x+s.vel.z*s.vel.z); }
static void scale(float k){ s.vel.x*=k; s.vel.z*=k; }
// Input direction is normalized world space. Projection allows diagonal air
// acceleration without discarding the component perpendicular to input.
void advance(float dx,float dz,int jump,int crouch,int pure_side,int pure_forward) {
    s.duck=crouch || (s.duck && blocked(s.pos,1.82f));
    float h=s.duck?1.18f:1.82f;
    if(jump && (!held || p.autojump)) queued=p.queue;
    else if(queued) queued--;
    held=jump;
    if(s.floor && queued) { s.floor=0; queued=0; s.vel.y=p.jump; }
    float v=speed();
    // A low crouch speed can make standing stop friction cancel every
    // acceleration tick from rest. Bound the friction floor while ducked.
    float stop=s.duck?min(p.stop,p.crouch):p.stop;
    if(s.floor && v>0) scale(max(0,v-max(v,stop)*p.friction*dt)/v);
    float wish=s.duck?p.crouch:p.speed, accel=s.floor?p.accel:p.air;
    if(!s.floor && pure_side && p.side_cap>0){wish=p.side_cap;accel=p.side_accel;}
    float gain=min(accel*wish*dt,max(0,wish-s.vel.x*dx-s.vel.z*dz));
    s.vel.x+=gain*dx;
    s.vel.z+=gain*dz;
    v=speed();
    if(!s.floor && pure_forward && v>.05f && p.steering>0) {
        float dot=max(0,(dx*s.vel.x+dz*s.vel.z)/v);
        float k=.48f*p.steering*dot*dot*dt;
        s.vel.x+=dx*k;
        s.vel.z+=dz*k;
        scale(v/speed());
    }
    if(v>p.limit) scale(p.limit/v);
    lateral(1,h);
    lateral(0,h);
    s.vel.y-=p.gravity*dt*.5f;
    float y=s.pos.y+s.vel.y*dt;
    float snap=s.floor?min(p.step,.235f):.00001f;
    float top=-10000;
    s.floor=0;
    for(int i=0;i<count;i++) {
        Box b=boxes[i];
        if(!overlap(b,s.pos)) continue;
        if(s.vel.y<=0 && b.hi.y<=s.pos.y+.00001f && b.hi.y>=y-snap)
            top=max(top,b.hi.y);
        if(s.vel.y>0 && s.pos.y+h<=b.lo.y+.00001f && y+h>=b.lo.y) {
            y=b.lo.y-h;
            s.vel.y=0;
        }
    }
    if(top>-10000) { y=top; s.floor=1; s.vel.y=0; }
    else s.vel.y-=p.gravity*dt*.5f;
    s.pos.y=y;
}
