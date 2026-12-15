# Local browser integration test with a mock JUCE bridge; not a native Windows host test.
import base64, io, math, struct, wave
from pathlib import Path
from playwright.sync_api import sync_playwright
html=(Path(__file__).resolve().parents[1]/'UI/index.html').read_text(encoding='utf-8')
f=io.BytesIO()
with wave.open(f,'wb') as w:
    w.setnchannels(2);w.setsampwidth(2);w.setframerate(48000)
    w.writeframes(b''.join(struct.pack('<hh',int(10000*math.sin(i*0.06)),int(10000*math.sin(i*.07))) for i in range(24000)))
with sync_playwright() as p:
    browser=p.chromium.launch(executable_path='/usr/bin/chromium',args=['--no-sandbox','--disable-dev-shm-usage'])
    page=browser.new_page(viewport={'width':1180,'height':750})
    errors=[];page.on('pageerror',lambda e: errors.append(str(e)))
    mock="""window.events=[];window.callbacks={};window.__JUCE__={backend:{emitEvent:(n,v)=>{events.push([n,v]);if(n==='stutterWavEnd')setTimeout(()=>callbacks.stutterWavReady(true),0)},addEventListener:(n,cb)=>callbacks[n]=cb}};window.fetch=async()=>new Response(Uint8Array.from(atob('"""+base64.b64encode(f.getvalue()).decode()+"""'),c=>c.charCodeAt(0)),{status:200});"""
    page.set_content(html.replace('<script>', '<script>'+mock+'\n',1))
    page.wait_for_function("events.some(e=>e[0]==='stutterReady')")
    assert page.locator('#theme option').count()==12
    assert page.locator('#record').is_hidden()
    page.locator('#autoCapture').click();assert page.evaluate("events.some(e=>e[0]==='stutterCapture')")
    page.evaluate("callbacks.stutterStatus({phase:1,generation:1,seconds:0,bpm:140})")
    assert page.locator('#bpm').input_value()=='140'
    page.evaluate("callbacks.stutterStatus({phase:2,generation:1,seconds:.5,bpm:140})")
    page.locator('#stop').click();assert page.evaluate("events.some(e=>e[0]==='stutterStop')")
    page.evaluate("callbacks.stutterStatus({phase:3,generation:1,seconds:.5,bpm:140})")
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
    page.locator('#export').click();assert page.evaluate("events.some(e=>e[0]==='stutterExport')")
    page.locator('#theme').select_option('black');assert page.locator('html').get_attribute('data-theme')=='black'
    page.locator('#foldAll').click();assert page.locator('.fx.collapsed').count()==9
    saved=result['settings'];saved['s']['phone']['value']=83;saved['s']['phone']['on']=True
    page.evaluate('(p)=>callbacks.stutterSettings(JSON.stringify(p))',saved)
    assert page.locator('#v-phone').inner_text()=='83%'
    assert not errors,errors
    print('PASS: mock native bridge, capture import, BPM, FIT BEAT, FX ONLY, WAV transfer, export, themes, fold, state restore')
    browser.close()
