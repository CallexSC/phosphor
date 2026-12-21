// Host-only design studies. Use the existing pose cache and monochrome inks.
static void partner(Cells &g, int x, int sign, bool skirt, int b)
{
  auto X = [=](int d){return x+sign*d;};
  g.disc(x+.5f,6.5f+b,skirt?2.4f:2.6f);
  if(skirt) g.disc(X(-2)+.5f,4.5f+b,1.3f);
  int w=skirt?1:2;
  g.rect(x-w,10+b,2*w+1,9);
  g.line(X(w),11+b,12.5f,2,skirt?1:2);
  g.line(X(-w),11+b,X(-5),15-b,skirt?1:2);
  g.line(X(-5),15-b,X(-4),18-b,skirt?1:2);
  if(skirt){
    for(int y=17;y<=24;y++){
      int r=1+(y-17)/2;
      g.rect(x-r, y, 2*r+1,1);
    }
  }
  g.line(X(-1),skirt?25:19,X(-3+b),31,skirt?1:2);
  g.line(X(1),skirt?25:19,X(2+b),31,skirt?1:2);
}

static void proposal(Cells &g,int design,int b)
{
  g.clear();
  if(design<=2){
    partner(g,6,1,design==2,b);
    partner(g,19,-1,design==2,1-b);
    g.rect(12,1,2,2);
  }else if(design==3){
    // Solo disco point, hand at hip, flares and four-point glints.
    g.disc(12,6+b,3);
    g.line(9,10+b,5,15,2);
    g.line(5,15,11,18,2);
    g.line(14,11+b,21,3,2);
    g.line(21,3,21,1);
    const float top[][2]={{8,10},{16,10},{15,15},{17,20},{10,20},{11,16}};
    g.poly(top,6);
    g.line(12,20,6,29,3);
    g.line(15,20,17+b,29,3);
    for(int i=0;i<4;i++){
      g.rect(5-i,28+i,4+i,1);
      g.rect(16+b,28+i,3+i,1);
    }
    for(int x:{3,22}){
      int y=x==3?5+b:21-b;
      g.line(x-2,y,x+2,y); g.line(x,y-3,x,y+3); g.rect(x-1,y-1,3,3);
    }
  }else{
    // Head tilt via beat bob, negative-space eyes and whiskers, curled tail.
    int y=10+b;
    for(int i=0;i<7;i++){
      g.rect(4,2+i+b,i+1,1); g.rect(18-i,2+i+b,i+1,1);
    }
    g.rect(4,y-4,15,10); g.rect(3,y-2,17,6);
    g.rect(6,y+6,11,1);
    for(int x:{7,14}) g.rect(x,y-2,2,3,0);
    g.rect(10,y+1,3,1,0); g.set(11,y+2,0);
    for(int x:{0,18}){
      g.rect(x,y+2,5,1); g.rect(x,y+4,5,1);
    }
    g.rect(8,18+b,7,10); g.disc(11.5f,25,5);
    g.line(9,25,8,30,3); g.line(13,25,14,30,3);
    g.rect(6,30,4,2); g.rect(13,30,4,2);
    g.line(15,28,21,28,2); g.line(21,28,24,25,2);
    g.line(24,25,24,20+b,2); g.line(24,20+b,21,20+b,2);
    g.line(21,20+b,21,22+b,2);
    g.line(8,21,4,23,2); g.line(4,23,2,19+b,2); g.disc(2,19+b,1.7f);
  }
}
