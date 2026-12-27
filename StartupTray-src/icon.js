// Optional source of the bundled multi-resolution Windows application icon.
const fs=require('node:fs');
const sizes=[16,20,24,32,40,48,64,128];
const head=Buffer.alloc(6+16*sizes.length);
head.writeUInt16LE(1,2);
head.writeUInt16LE(sizes.length,4);
const parts=[head];
let off=head.length;
sizes.forEach((n,i)=>{
  const mask=Math.ceil(n/32)*4, data=Buffer.alloc(40+n*n*4+mask*n);
  data.writeUInt32LE(40,0);data.writeUInt32LE(n,4);data.writeUInt32LE(2*n,8);
  data.writeUInt16LE(1,12);data.writeUInt16LE(32,14);
  for(let y=0;y<n;y++)for(let x=0;x<n;x++){
    const p=40+4*((n-1-y)*n+x);
    let a=0,b=0,c=0;
    for(let h=0;h<6;h++)for(let w=0;w<6;w++){
      const u=(x+(w+.5)/6)*32/n-16,v=(y+(h+.5)/6)*32/n-16;
      if(Math.hypot(Math.max(0,Math.abs(u)-7),Math.max(0,Math.abs(v)-7))>8.4)continue;
      a++;
      // A paper plane with two folded wings. Pixel samples are averaged at every ICO size.
      const triangle=(ax,ay,bx,by,cx,cy)=>{
        const d=(x1,y1,x2,y2)=>(u-x1)*(y2-y1)-(v-y1)*(x2-x1);
        const d1=d(ax,ay,bx,by),d2=d(bx,by,cx,cy),d3=d(cx,cy,ax,ay);
        return (Math.min(d1,d2,d3)>=0 || Math.max(d1,d2,d3)<=0);
      };
      if(triangle(-11,-1,10,-10,-3,2)||triangle(-3,2,10,-10,3,-3)) b++;
      else if(triangle(-1,4,10,-10,4,11)||triangle(-3,2,0,5,-3,8)) c++;
    }
    const t=(x+1.3*y)/(2.3*n);
    [246-30*t,132-80*t,41+44*t].forEach((base,k)=>{
      const tray=[246,248,119][k];
      data[p+k]=Math.round((base*(a-b-c)+255*b+tray*c)/(a||1));
    });
    data[p+3]=Math.round(a/36*255);
    if(!a)data[40+4*n*n+mask*(n-1-y)+(x>>3)]|=128>>(x%8);
  }
  const j=6+i*16;head[j]=head[j+1]=n;head.writeUInt16LE(1,j+4);head.writeUInt16LE(32,j+6);
  head.writeUInt32LE(data.length,j+8);head.writeUInt32LE(off,j+12);
  parts.push(data);off+=data.length;
});
fs.writeFileSync(__dirname+'/power.ico', Buffer.concat(parts));
