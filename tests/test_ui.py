# Local browser integration test with a mock JUCE bridge; not a native Windows host test.
import base64, io, math, os, struct, wave
from pathlib import Path
from playwright.sync_api import sync_playwright
html=(Path(__file__).resolve().parents[1]/'UI/index.html').read_text(encoding='utf-8')
f=io.BytesIO()
with wave.open(f,'wb') as w:
    w.setnchannels(2);w.setsampwidth(2);w.setframerate(48000)
    w.writeframes(b''.join(struct.pack('<hh',int(10000*math.sin(i*0.06)),int(10000*math.sin(i*.07))) for i in range(24000)))
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path=os.environ.get('CHROMIUM_PATH'),args=['--no-sandbox','--disable-dev-shm-usage'])
    page=browser.new_page(viewport={'width':1180,'height':750})
    errors=[];page.on('pageerror',lambda e: errors.append(str(e)))
    mock="""window.events=[];window.callbacks={};window.__JUCE__={backend:{emitEvent:(n,v)=>{events.push([n,v]);if(n==='stutterWavEnd')setTimeout(()=>callbacks.stutterWavReady(v.id),0)},addEventListener:(n,cb)=>callbacks[n]=cb}};window.fetch=async()=>new Response(Uint8Array.from(atob('"""+base64.b64encode(f.getvalue()).decode()+"""'),c=>c.charCodeAt(0)),{status:200});"""
    page.set_content(html.replace('<script>', '<script>'+mock+'\n',1))
    page.wait_for_function("events.some(e=>e[0]==='stutterReady')")
    assert page.locator('#theme option').count()==12
    assert page.locator('#record').is_hidden()
    page.locator('#autoCapture').click();assert page.evaluate("events.some(e=>e[0]==='stutterCapture')")
    page.evaluate("callbacks.stutterStatus({phase:1,generation:1,seconds:0,bpm:140})")
    assert page.locator('#bpm').input_value()=='140'
    page.evaluate("callbacks.stutterStatus({phase:2,generation:1,seconds:.5,bpm:140})")
    page.locator('#stop').click();assert page.evaluate("events.some(e=>e[0]==='stutterStop')")
    page.evaluate("callbacks.stutterStatus({phase:3,generation:1,seconds:.5,bpm:140,timed:true,musical:true,originSeconds:8*60/140,originBeat:8,captureBpm:140,numerator:4,denominator:4})")
    page.wait_for_function("events.some(e=>e[0]==='stutterWavEnd')")
    assert 'FL MIXER INPUT' in page.locator('#waveinfo').inner_text()
    page.locator('#fxonly').check();page.locator('#fit').uncheck();page.locator('#fit').check()
    page.wait_for_timeout(1000)
    result=page.evaluate('''()=>{let id=events.filter(e=>e[0]==='stutterWavEnd').at(-1)[1].id;return {begin:events.find(e=>e[0]==='stutterWavBegin'&&e[1].id===id)[1],chunks:events.filter(e=>e[0]==='stutterWavChunk'&&e[1].id===id).map(e=>e[1].data),settings:JSON.parse(events.filter(e=>e[0]==='stutterSettingsSave').at(-1)[1]), plan:plan(), grid:60/bpm()*4/rate}}''')
    data=b''.join(base64.b64decode(x) for x in result['chunks'])
    assert len(data)==result['begin']['bytes'] and data[:4]==b'RIFF'
    assert result['settings']['fxOnly'] and result['settings']['fit'] and result['settings']['bpm']==140
    assert abs(result['plan']['t']/result['grid']-round(result['plan']['t']/result['grid']))<1e-8
    with wave.open(io.BytesIO(data),'rb') as w:assert w.getnchannels()==2 and w.getframerate()==48000
    assert page.locator('#bpmLabel').inner_text()=='AUTO BPM'
    assert 'Takt 3' in page.locator('#capturePosition').inner_text()
    assert result['plan']['placement'] is not None
    target=result['plan']['placement']
    assert abs(target['startBeat']/target['grid']-round(target['startBeat']/target['grid']))<1e-7
    assert abs(target['startBeat']+result['plan']['outputLead']*140/60-target['anchorBeat'])<140/60/48000
    assert 'QN' in result['begin']['name'] and 'FXONLY' in result['begin']['name']
    assert page.locator('#targetPosition').inner_text()!='Manuell platzieren'
    page.locator('#export').click()
    page.wait_for_function("events.some(e=>e[0]==='stutterExport')")
    page.evaluate("callbacks.stutterFileSaved({name:'STUTTER-test.wav'})")
    assert 'WAV gespeichert' in page.locator('#status').inner_text()
    # Dry original absent in FX ONLY; it is restored when the checkbox is off.
    fx=page.evaluate("()=>{let p=plan(),o=getRender();return {frames:o[0].length,lead:Math.round(p.outputLead*SR)}}")
    assert abs(fx['frames']-fx['lead'])<=1
    page.locator('#fxonly').uncheck()
    dry=page.evaluate("()=>{let p=plan(),o=getRender();return {frames:o[0].length,lead:Math.round(p.outputLead*SR),tailEnergy:o[0].slice(Math.round(p.outputLead*SR)+100).reduce((a,v)=>a+Math.abs(v),0)}}")
    assert dry['frames']>dry['lead'] and dry['tailEnergy']>1
    page.locator('#fxonly').check()
    # Moving the selection and adding a riser recomputes the target.
    page.evaluate("()=>{a=.12;b=.3;s.space.on=true;s.space.choice=2;s.space.value=65;spaceBars=.5;changed()}")
    q=page.evaluate("plan()")
    assert abs(q['placement']['startBeat']+q['outputLead']*140/60-q['placement']['anchorBeat'])<140/60/48000
    # Beat anchor persists if the host playhead moves during/after rendering.
    page.evaluate("callbacks.stutterStatus({phase:3,generation:1,seconds:.5,bpm:140,timed:true,musical:true,originBeat:100,captureBpm:140,numerator:4,denominator:4})")
    assert abs(page.evaluate("capturePosition.originBeat")-8)<1e-8
    # Song start crop never produces a negative playlist address.
    page.evaluate("()=>{capturePosition.originBeat=.5;changed()}")
    q=page.evaluate("plan()")
    assert q['placement']['startBeat']==0 and q['placement']['clipped']
    assert abs(q['outputLead']*140/60-q['placement']['anchorBeat'])<140/60/48000
    # Imported/untimed material cannot pretend it has a song position.
    page.evaluate("()=>{capturePosition=null;changed()}")
    assert page.locator('#targetPosition').inner_text()=='Manuell platzieren'

    page.locator('#theme').select_option('black');assert page.locator('html').get_attribute('data-theme')=='black'
    page.locator('#foldAll').click();assert page.locator('.fx.collapsed').count()==9
    saved=result['settings'];saved['s']['phone']['value']=83;saved['s']['phone']['on']=True
    page.evaluate('(p)=>callbacks.stutterSettings(JSON.stringify(p))',saved)
    assert page.locator('#v-phone').inner_text()=='83%'
    assert not errors,errors
    print('PASS: mock native bridge, capture import, BPM, FIT BEAT, FX ONLY, WAV transfer, export, themes, fold, state restore')
    browser.close()
