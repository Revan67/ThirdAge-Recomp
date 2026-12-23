import unittest
from nv2a_hlsl import vertex, combiner, Unsupported


class TranslatorTests(unittest.TestCase):
    # MOV oPos, v0
    mov = (0, 1 << 21 | 0x1b, 2 << 26, 0xf801)

    def test_position(self):
        source, masks = vertex([self.mov])
        self.assertEqual(masks, [15]+[0]*15)
        self.assertIn("v[0].xyzw",source)
        self.assertIn("o[0].xyzw=mv.xyzw",source)

    def test_alias(self):
        _,x,y,_=self.mov
        source,_=vertex([(0,x,y,0xfc00001)])
        self.assertIn("o[0].xyzw=mv.xyzw", source)

    def test_reject(self):
        _,x,y,z=self.mov
        for words in ([],[self.mov,self.mov],[(0,x,y,z^1)],[(0,x,y,z|2)],
                      [(0,x,y,z^2048)],[(0,x,0,z)],[(0,x,y,z^4096)],
                      [(0,13<<21,y,z)],[(0,x,15<<28|1<<26,z)],
                      [(0,x|(192<<13),3<<26,z)]):
            with self.subTest(words=words), self.assertRaises(Unsupported):
                vertex(words)

    def test_combiner(self):
        state=[1,1,0x08040000,0x18140000,0x10c00,0x10c00,12,0x1c80]
        source=combiner(*state)
        self.assertIn("texel.rgb",source)
        self.assertIn("diffuse.a",source)
        for i in range(len(state)):
            alt=state.copy()
            alt[i]^=1
            with self.assertRaises(Unsupported):
                combiner(*alt)


if __name__=="__main__":
    unittest.main()
