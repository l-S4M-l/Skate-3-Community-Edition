"""The world programs' texture steps (generate_world_shader.early_gradients), on made-up programs."""
import unittest
from generate_world_shader import early_gradients

SAMPLERS = '#define xe_sampler1_fff samplers[0]\n#define xe_sampler2_fff samplers[1]\n'


def steps(lines, name='program', sampler=1, read='whole_tex'):
    code = f'{SAMPLERS}{lines}vec3 _9 = vec3(_1, _2, 0.0);\n_10 = s3_world_{read}(sampler2D(xe_texture1_2d_u, xe_sampler{sampler}_fff), _9, _7, _8);'
    return early_gradients(name, code).split('\n')[-1].split(', _9, ')[-1]


class WorldStepTests(unittest.TestCase):
    def test_a_uv_and_a_scaled_uv(self):
        plain = 'xe_var_registers[0] = inputs[0];\nfloat _1 = xe_var_registers[0].zw.x + 0.5;\nfloat _2 = xe_var_registers[0].zw.y;\n'
        self.assertEqual(steps(plain), 'vec2(s3_step_dx[0].z, s3_step_dx[0].w), vec2(s3_step_dy[0].z, s3_step_dy[0].w));')
        scaled = ('xe_var_registers[0] = inputs[0];\nxe_var_registers[3] = inputs[3];\ns3_precise vec2 _4 = xe_var_registers[0].yx * xe_var_registers[3].ww;\n'
                  'vec2 _5 = s3_z2(spvNMin(_4, _4), _4);\nxe_var_registers[0] = vec4(_5.x, _5.y, 1.0, 1.0);\nfloat _1 = xe_var_registers[0].y;\nfloat _2 = xe_var_registers[0].x;\n')
        for name in ('program', 'skate1_program'): # (Skate 1's w is an interpolator like any other, the UV's own step still counts)
            self.assertEqual(steps(scaled, name).split('), vec2')[0] + ')', 'vec2((s3_step_dx[0].x * inputs[3].w), (s3_step_dx[0].y * inputs[3].w))')

    def test_what_stands_still(self):
        moved_by_a_texel = 'vec4 _6;\n_6 = s3_world_own_lod(a, b, 0.0);\nfloat _1 = inputs[1].x + (_6.x * c[2].y);\nfloat _2 = -inputs[1].y;\n'
        self.assertEqual(steps(moved_by_a_texel).split('), vec2')[0], 'vec2(s3_step_dx[1].x, (-s3_step_dx[1].y)')
        ramp = 'float _1 = inputs[1].x;\nfloat _2 = 0.0;\n'
        self.assertTrue(steps(ramp, sampler=2).startswith('vec2(s3_step_dx[1].x, 0.0), '))
        with self.assertRaisesRegex(ValueError, 'does not move with the screen'):
            steps(ramp)

    def test_other_reads_keep_their_own(self):
        self.assertEqual(steps('float _1 = 0.0;\nfloat _2 = 0.0;\n', read='cube_tex'), '_7, _8);')


if __name__ == '__main__':
    unittest.main()
