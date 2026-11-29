"""Synthetic worker contract tests; no live game launch."""
import importlib.util
from pathlib import Path
import unittest
import os
import subprocess
import sys
import time
import ctypes as C
from ctypes import wintypes as W

spec = importlib.util.spec_from_file_location('worker', Path(__file__).with_name('worker.py'))
worker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(worker)


class WorkerTests(unittest.TestCase):
    def test_unknown_is_not_success(self):
        result = worker.parse_trace('unrecognized trace', 5, False)
        self.assertEqual(result['stop_reason'], 'unclassified_stop')
        self.assertIsNone(result['gp_consumed_command'])
        self.assertFalse(result['profile_success'])

    def test_dma_not_instruction(self):
        result = worker.parse_trace('VP-SUMMARY published=1 instruction_reads=0 DMA_reads=192 nonzero_reads=128', 5, False)
        self.assertEqual(result['direct_mix_instruction_reads'], 0)
        self.assertEqual(result['dma_mix_reads'], 192)
        self.assertIsNone(result['effects_consumed'])

    def test_stop_control_preserved(self):
        result = worker.parse_trace('TIMELINE FAILED node=001E descriptor=00401E 0049E2 000280 ;\n', 5, False)
        self.assertEqual(result['stop_control'], '0049E2')
        self.assertFalse(result['profile_success'])

    def test_timeout(self):
        self.assertEqual(worker.parse_trace('', None, True)['stop_reason'], 'timeout')

    def test_output_escape_rejected(self):
        with self.assertRaises(ValueError):
            worker.private(worker.ROOT / 'src/main.c')

    def test_gated_child_without_authorization_exits(self):
        result=subprocess.run([sys.executable,str(Path(worker.__file__)),'_child','must-not-execute'],input=b'',capture_output=True,timeout=5)
        self.assertEqual(result.returncode,130)

    def test_stop_register_snapshot(self):
        result=worker.parse_trace('STOP-REGISTERS'+' 123456'*64+'\nSTOP-COMMAND-X0..5'+' 000003'*6,5,False)
        self.assertEqual(len(result['stop_registers']),64)
        self.assertEqual(result['stop_command_block'][4],'000003')

    @unittest.skipUnless(os.name=='nt','Windows job-object lifetime test')
    def test_killing_supervisor_kills_child_without_restart(self):
        code = ("import sys,time,subprocess;sys.path.insert(0,sys.argv[1]);import worker;"
                "j=worker.Job();p=subprocess.Popen([sys.executable,'-c','import time;time.sleep(30)']);"
                "j.assign(p);print(p.pid,flush=True);time.sleep(30)")
        parent=subprocess.Popen([sys.executable,'-c',code,str(Path(__file__).parent)],stdout=subprocess.PIPE,text=True)
        try:
            pid=int(parent.stdout.readline())
            parent.kill();parent.wait(timeout=5)
            k=C.WinDLL('kernel32',use_last_error=True)
            k.OpenProcess.argtypes=[W.DWORD,W.BOOL,W.DWORD];k.OpenProcess.restype=W.HANDLE
            k.GetExitCodeProcess.argtypes=[W.HANDLE,C.POINTER(W.DWORD)]
            k.CloseHandle.argtypes=[W.HANDLE]
            stopped=False
            for _ in range(20):
                handle=k.OpenProcess(0x1000,False,pid)
                if not handle:
                    stopped=True;break
                value=W.DWORD()
                ok=k.GetExitCodeProcess(handle,C.byref(value));k.CloseHandle(handle)
                if ok and value.value!=259:
                    stopped=True;break
                time.sleep(.05)
            self.assertTrue(stopped,'Child survived supervisor termination')
        finally:
            if parent.poll() is None:parent.kill();parent.wait(timeout=5)
            parent.stdout.close()


if __name__ == '__main__':
    unittest.main()
