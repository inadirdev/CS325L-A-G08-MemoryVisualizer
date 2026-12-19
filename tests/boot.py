"""Boot the included kernel and run the three user programs against it."""
import subprocess, os, select, time, re
from pathlib import Path
os.chdir(Path(__file__).resolve().parent.parent/'xv6')
subprocess.run(['make','-j2','kernel/kernel','fs.img'],check=True)
q=subprocess.Popen(['qemu-system-riscv64','-machine','virt','-bios','none','-kernel','kernel/kernel',
 '-m','128M','-smp','3','-nographic','-global','virtio-mmio.force-legacy=false',
 '-drive','file=fs.img,if=none,format=raw,id=x0','-device','virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0'],
 stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
def prompt():
    buf=b''
    end=time.monotonic()+40
    while not buf.endswith(b'$ '):
        if time.monotonic()>end or q.poll()!=None: raise RuntimeError('No xv6 prompt')
        if select.select([q.stdout],[],[],1)[0]:
            data=os.read(q.stdout.fileno(),4096)
            buf+=data
            print(data.decode(errors='replace'),end='',flush=True)
    return buf
try:
    prompt()
    for cmd,expected in [(b'pftest',rb'pftest: 3 lazy faults'),(b'tlbtest',rb'tlbtest: ([3-9]|[1-9][0-9]+) more dispatches'),(b'memtest',rb'memtest: address space grew by 4096 bytes')]:
        q.stdin.write(cmd+b'\n');q.stdin.flush()
        assert re.search(expected,prompt()),cmd
    print('PASS: three xv6 programs')
finally:
    if q.poll() is None:
        q.stdin.write(b'\x01x');q.stdin.flush()
        try:q.wait(timeout=4)
        except subprocess.TimeoutExpired:q.kill();q.wait()
