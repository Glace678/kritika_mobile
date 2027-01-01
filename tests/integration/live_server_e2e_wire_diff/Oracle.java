import org.jfzr.protocol.FrameCodec;
import org.jfzr.crypto.SboxCryptor;

public final class Oracle {
  static String hash(byte[] bytes) {
    long h=0xcbf29ce484222325L;
    for(byte b:bytes){h^=b&255L;h*=1099511628211L;}
    return Long.toUnsignedString(h,16);
  }
  public static void main(String[] args) {
    for(int profile:new int[]{21984,29662,64682}) for(int n:new int[]{0,1,255,256,65529}) {
      byte[] body=new byte[n];
      for(int i=0;i<n;++i)body[i]=(byte)(i*13+9);
      byte[] frame=FrameCodec.assemble(profile,0x1234,FrameCodec.tail(0x1234,body));
      System.out.print("F "+profile+" "+n+" "+hash(frame)+" ");
      for(int count:new int[]{0,5,6,frame.length-1,frame.length})
        System.out.print(FrameCodec.validate(frame,count).reject()+" ");
      System.out.println();
    }
    byte[] bad={5,0,(byte)0xe0,0x55,0,0};
    System.out.print("B "+FrameCodec.validate(bad,6).reject()+" ");
    bad[0]=6;bad[2]=0;bad[3]=0;System.out.println(FrameCodec.validate(bad,6).reject());
    for(int start:new int[]{0,255,256,-1,-2,0x12345678,0x80000000}) {
      byte[] data=new byte[1040];
      for(int i=0;i<data.length;++i)data[i]=(byte)(i*11+5);
      SboxCryptor tr=SboxCryptor.forServerDownlink(start);
      tr.encodeInPlace(data,4,256);tr.encodeInPlace(data,260,773);
      System.out.print("T "+Integer.toUnsignedString(start)+" "+SboxCryptor.rowOf(start)+" "+
        Integer.toUnsignedString(tr.counter())+" "+hash(data)+" ");
      SboxCryptor inverse=SboxCryptor.forClientUplink(start);
      inverse.decodeInPlace(data,4,256);inverse.decodeInPlace(data,260,773);
      System.out.println(hash(data));
    }
  }
}
