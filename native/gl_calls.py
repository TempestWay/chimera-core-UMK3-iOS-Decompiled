"""C subset of miniBox's GL bridge. Use the kit's append-only opcode order."""
def generate(master,out):
    names=[s for line in master.read_text().splitlines() if (s:=line.partition('#')[0].strip())]
    types=dict(i='int',f='float',b='unsigned char',p='const void *',d='double')
    calls=dict(GenTextures='ip',BindTexture='ii',TexParameteri='iii',TexImage2D='iiiiiiiip',
        GenFramebuffers='ip',BindFramebuffer='ii',GenRenderbuffers='ip',BindRenderbuffer='ii',
        RenderbufferStorage='iiii',FramebufferRenderbuffer='iiii',CheckFramebufferStatus='i',
        Viewport='iiii',Scissor='iiii',Enable='i',Disable='i',ClearColor='ffff',ClearDepth='d',
        Clear='i',DepthMask='b',DepthFunc='i',ColorMask='bbbb',AlphaFunc='if',BlendFunc='ii',
        CullFace='i',TexEnvi='iii',EnableClientState='i',VertexPointer='iiip',TexCoordPointer='iiip',
        ColorPointer='iiip',DrawArrays='iii',ReadPixels='iiiiiip',BlitFramebuffer='iiiiiiiiii')
    with out.open('w') as f:
        print('#define GL_REQUIRED',1+max(names.index('gl'+k) for k in calls),file=f)
        for name,signature in calls.items():
            op=100+names.index('gl'+name)
            args=[types[t]+' a'+str(i) for i,t in enumerate(signature)]
            values=[a.split()[-1] for a in args]
            print('static unsigned gpu'+name+'('+','.join(args)+'){',file=f)
            print('    struct {'+';'.join(args)+';} params={'+','.join(values)+'};',file=f)
            print('    return bridge('+str(op)+',(uintptr_t)&params,0,0,0,0);}',file=f)
