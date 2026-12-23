import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
import {createServer} from 'node:http';
import {spawn} from 'node:child_process';
import readline from 'node:readline';
const [backend, binary] = process.argv.slice(2);
const require = createRequire(backend + '/package.json');
const {Server} = require('socket.io');
const WebSocket = require('ws');
const http = createServer();
const io = new Server(http, {pingInterval:100, pingTimeout:2000});
const namespace = io.of('/ws/iot');
let interaction=false, sync=false, pause=false, update=false, pings=0;
namespace.use((socket,next) => {
  assert.equal(socket.handshake.query.deviceId,'TEST-ESP');
  assert.equal(socket.handshake.query.accessKey,'local-fixture-only');
  next();
});
namespace.on('connection', socket => {
  socket.emit('sync-request',true);
  socket.emit('pause-request',{countdown_seconds:7});
  socket.emit('update-version',{device_patch_id:'PI-PATCH-IGNORED'});
  socket.on('iot-interacted',data => {
    assert.deepEqual(data,{device_id:'TEST-ESP',program_id:'TEST-PROGRAM'});
    interaction=true;
  });
});
await new Promise(resolve=>http.listen(0,'127.0.0.1',resolve));
const port=http.address().port;
const adapter=spawn(binary,['--socket-loop'],{stdio:['pipe','pipe','inherit'],windowsHide:true});
const ws=new WebSocket('ws://127.0.0.1:'+port+'/socket.io/?EIO=4&transport=websocket&type=device&deviceId=TEST-ESP&accessKey=local-fixture-only');
ws.on('message',data=>adapter.stdin.write(data.toString()+'\n'));
let adapterError;
adapter.on('error',e=>adapterError=e);
readline.createInterface({input:adapter.stdout}).on('line',line=>{
  const packet=JSON.parse(line);
  if(packet.reply && ws.readyState===WebSocket.OPEN)ws.send(packet.reply);
  if(packet.kind===2)++pings;
  if(packet.kind===4)sync=true;
  if(packet.kind===5){pause=true;assert.equal(packet.seconds,7);}
  if(packet.kind===6)update=true;
});
try {
  const deadline=Date.now()+5000;
  while(Date.now()<deadline && !(interaction&&sync&&pause&&update&&pings>=2))
    await new Promise(resolve=>setTimeout(resolve,50));
  if(adapterError)throw adapterError;
  assert(interaction&&sync&&pause&&update&&pings>=2,'namespace, events, interaction and EIO4 heartbeat must all work');
  console.log('PASS: firmware C++ protocol with real local Socket.IO server: authentication query, namespace, events, interaction and heartbeat.');
} finally {
  ws.terminate();adapter.stdin.end();adapter.kill();
  await new Promise(resolve=>io.close(resolve));http.close();
}