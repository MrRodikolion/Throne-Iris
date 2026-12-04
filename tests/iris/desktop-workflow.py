"""Link the workflow driver against the production Qt target; run four isolated launches.
Usage: python3 tests/iris/desktop-workflow.py /path/to/finished/ninja/build
Needs the same compiler and Qt runtime as the selected CMake build.
"""
import os, pathlib as p, shlex, subprocess as sp, sys, tempfile, shutil
build=p.Path(sys.argv[1]).resolve()
source=p.Path(__file__).with_name('desktop-workflow.cpp').resolve()
with tempfile.TemporaryDirectory(prefix='iris-gui-') as tmp:
    stage=p.Path(tmp)
    lines=sp.check_output(['ninja','-t','commands','Throne'],cwd=build,text=True).splitlines()
    cc=shlex.split(next(x for x in lines if ' -c ' in x and x.endswith('/src/main.cpp')))
    for opt,file in [('-MT','driver.o'),('-MF','driver.d'),('-o','driver.o')]:
        if opt in cc: cc[cc.index(opt)+1]=str(stage/file)
    cc[cc.index('-c')+1]=str(source)
    cc.extend(['-O0','-g0'])
    sp.run(cc,cwd=build,check=True)
    ld=shlex.split(lines[-1].split('&&')[1])
    ld=[str(stage/'driver.o') if arg.endswith('/src/main.cpp.o') else arg for arg in ld if not arg.startswith('-Wl,--dependency-file')]
    ld[ld.index('-o')+1]=str(stage/'driver')
    sp.run(ld,cwd=build,check=True)
    env=dict(os.environ,HOME=str(stage),IRIS_TEST_ISOLATED='1',QT_QPA_PLATFORM='offscreen')
    env.pop('QT_SCALE_FACTOR',None)
    for key in ['XDG_DATA_HOME','XDG_CACHE_HOME','XDG_CONFIG_HOME','XDG_RUNTIME_DIR']:
        d=stage/key;d.mkdir(mode=0o700);env[key]=str(d)
    if (build/'ru_RU.qm').is_file():
        (stage/'translations').mkdir();shutil.copy(build/'ru_RU.qm',stage/'translations')
        env['LANG']='ru_RU.UTF-8';env['LC_ALL']='ru_RU.UTF-8'
    for i in range(1,5):
        sp.run([stage/'driver',str(i),stage/'app'],env=env,cwd=stage,timeout=45,check=True)
