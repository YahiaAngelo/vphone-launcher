// job.js: a small Metal job after gpurec.js has its hooks in: clear a 64x64 texture, copy it to a buffer, read it back
setTimeout(() => { try {
    const say = s => console.log('GPUREC ' + JSON.stringify({ k: 'step', n: N++, s })), M = Module.load('/System/Library/Frameworks/Metal.framework/Metal');
    say('device'); const d = new ObjC.Object(new NativeFunction(M.getExportByName('MTLCreateSystemDefaultDevice'), 'pointer', [])()); say('name ' + d.name());
    say('queue'); const q = d.newCommandQueue(); say('texture'); const t = ObjC.classes.MTLTextureDescriptor.texture2DDescriptorWithPixelFormat_width_height_mipmapped_(80, 64, 64, 0); t.setUsage_(5); t.setStorageMode_(2); const x = d.newTextureWithDescriptor_(t);
    say('buffer'); const b = d.newBufferWithLength_options_(16384, 0); say('command buffer'); const c = q.commandBuffer(); const p = ObjC.classes.MTLRenderPassDescriptor.renderPassDescriptor(); const a = p.colorAttachments().objectAtIndexedSubscript_(0); a.setTexture_(x); a.setLoadAction_(2); a.setStoreAction_(1); a.setClearColor_([0.25, 0.5, 0.75, 1.0]);
    const e = c.renderCommandEncoderWithDescriptor_(p); e.endEncoding(); const l = c.blitCommandEncoder(); l.copyFromTexture_sourceSlice_sourceLevel_sourceOrigin_sourceSize_toBuffer_destinationOffset_destinationBytesPerRow_destinationBytesPerImage_(x, 0, 0, [0, 0, 0], [64, 64, 1], b, 0, 256, 16384); l.endEncoding();
    say('commit'); c.commit(); say('wait'); c.waitUntilCompleted(); dumpPages('done'); say('done, status ' + c.status() + ' error ' + c.error() + ' pixel ' + b.contents().readU32().toString(16));
} catch (e) { console.log('GPUREC failed ' + e + ' ' + e.stack); } }, 500);
