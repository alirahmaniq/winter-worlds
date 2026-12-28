const fs=require("fs"),a=fs.readFileSync(require("path").join(__dirname,"../pack/Globe.bin")),assert=require("assert"),off=i=>a.readUInt32LE(16+i*4);
assert.equal(off(1760),a.length);let max=0;
for(let i=0;i<1760;i++){
 let p=off(i),n=a.readUInt16LE(p),size=a.readUInt16LE(p+2),j=p+n*4+4;
 max=Math.max(max,off(i+1)-p);
 assert(j+size<=off(i+1)&&off(i+1)-p<=65536);
 const jpg=a.subarray(j,j+size);
 let b=jpg.indexOf(Buffer.from([255,192]));
 assert(b>=0&&jpg.readUInt16BE(b+5)==384&&jpg.readUInt16BE(b+7)==432);
 for(let k=p+4;k<j;k+=4){let z=a.readUInt32LE(k),x=(z>>9)&511,e=z&511,y=z>>18;assert(x<e&&e<=432&&y<384)}
}
console.log('1760 valid frame packets, max bytes',max);
