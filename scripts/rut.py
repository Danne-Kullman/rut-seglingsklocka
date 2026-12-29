"""RUT local build runner. Requires Python 3.9+ and Arduino CLI."""
import json, os, sys, shutil, subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT)
LOCAL=Path('config/rut.local.json')
cfg=json.loads(LOCAL.read_text() if LOCAL.exists() else Path('config/rut.example.json').read_text())
cli=shutil.which('arduino-cli') or next((p for p in ['/opt/homebrew/bin/arduino-cli','/usr/local/bin/arduino-cli'] if Path(p).is_file()),None)
def fail(message): raise SystemExit(message)
def run(args,env=None):
    r=subprocess.run(args,env=env)
    if r.returncode: raise SystemExit(r.returncode)
def setup(target):
    c=cfg[target]
    sketch=ROOT/'firmware'/c['sketch']
    home=Path(c['sketchbook']).expanduser().resolve()
    env=dict(os.environ,ARDUINO_DIRECTORIES_USER=str(home))
    return c,sketch,home,env
def port(target):
    name=cfg[target]['port']
    if not name or name==cfg['display4' if target=='watch' else 'watch']['port']:
        fail('Set distinct serial ports in config/rut.local.json')
    if not Path(name).exists():fail('Missing '+name+' — run devices and update config/rut.local.json')
    return name
def build(target):
    c,sketch,home,env=setup(target)
    out=ROOT/'build'/target
    if out.is_symlink() or out.parent.is_symlink():fail('Refusing to clean a symlinked build folder.')
    if not (sketch/'wifi_config.h').is_file():fail('Configure '+str(sketch/'wifi_config.h')+' from its example first.')
    if not (home/'libraries').is_dir():fail('Missing libraries in '+str(home))
    print('Building',target,'using',home,'\n',c['fqbn'],flush=True)
    out.mkdir(parents=True,exist_ok=True)
    run([cli,'compile','--fqbn',c['fqbn'],'--build-path',str(out),'--clean',str(sketch)],env)
    for suffix in ['.ino.bin','.ino.partitions.bin','.ino.bootloader.bin']:
        if not (out/(sketch.name+suffix)).is_file():fail('Missing output '+suffix)
    print('Build complete:',out,flush=True)
def main():
    if not cli:fail('Arduino CLI missing. Install it with brew install arduino-cli.')
    op=sys.argv[1] if len(sys.argv)>1 else 'check'
    target=sys.argv[2] if len(sys.argv)>2 else 'all'
    if op=='devices':return run([cli,'board','list'])
    if op=='check':
        run([cli,'version']);run([cli,'core','list'])
        for t in ['watch','display4']:
            c,d,h,env=setup(t)
            print(t,h,c['fqbn'],flush=True)
            for name in ['wifi_config.h']+(['victron_config.h'] if t=='display4' else []):
                print(name,'present' if (d/name).is_file() else 'missing',flush=True)
            run([cli,'lib','list'],env)
        return
    if op=='sim':
        sim=Path('simulator/display4/rut_usb.py')
        if not sim.is_file():fail('Missing '+str(sim))
        return run([sys.executable,str(sim),port('display4')]+(['--victron'] if target=='victron' else []))
    if op=='build' and target=='all':
        build('watch');build('display4');return
    if target not in ('watch','display4'):fail('Choose watch or display4.')
    if op=='build':return build(target)
    c,d,h,env=setup(target)
    if op=='monitor':return run([cli,'monitor','-p',port(target),'--config','baudrate=115200'],env)
    if op=='upload':
        p=port(target)
        if input('Confirm the physical device on '+p+' by typing '+target+': ').strip()!=target:fail('Cancelled.')
        build(target)
        run([cli,'upload','--fqbn',c['fqbn'],'--input-dir',str(ROOT/'build'/target),'-p',port(target),str(d)],env)
        return
    fail('Use check, devices, build, upload, monitor or sim.')
if __name__=='__main__':
    try:main()
    except KeyboardInterrupt:sys.exit(130)
