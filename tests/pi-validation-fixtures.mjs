import fs from 'node:fs';
import path from 'node:path';
const [pi, output] = process.argv.slice(2);
const source = fs.readFileSync(path.join(pi, 'services/ValidationService.js'), 'utf8');
const {default: Validation} = await import('data:text/javascript;base64,' + Buffer.from(source).toString('base64'));
const fixtures = [];
let seed = 918273;
function random() { seed = (1664525 * seed + 1013904223) >>> 0; return seed / 2**32; }
for (const window of [0, 0.01, 2]) for (const range of [false, true]) for (const accept of [false, true]) {
  const rules = [
    {RuleName:'ALLOWABLE_ERROR', Value:'0.03'},
    {RuleName:'FRAUD_TIME_WINDOW_MINUTES', Value:String(window)},
    {RuleName:'VALIDATE_WEIGHT_RANGE', Value:String(range)},
    {RuleName:'ACCEPT_DIFFERENCE_RFID', Value:String(accept)}
  ];
  const v = new Validation();
  v.setValidationRules(rules);
  v.setLanguageService({getTranslation: async key => key});
  let now = 1760000000000;
  const rows = [];
  for (let i=0;i<180;i++) {
    now += [0,599,600,119999,120000,120001][i%6];
    const weight = [1,1.03,1.030001,0.9,1.2,2,1.15][Math.floor(random()*7)];
    const card = ['123','456','789'][Math.floor(random()*3)];
    const bounds = [['0,9','1,2'],['1.2','0.9'],['',''],['1.1',''],[' 0.9 ',' 1.2 ']][i%5];
    Date.now = () => now;
    const result = await v.validateData({weight, rfid:card, min_value:bounds[0], max_value:bounds[1]});
    rows.push({now,weight,card,min:bounds[0],max:bounds[1],valid:result.result.isValid});
  }
  fixtures.push({rules:rules.map(r=>({name:r.RuleName,value:r.Value})),rows});
}
fs.writeFileSync(output,JSON.stringify(fixtures));
console.log('Generated 2160 expected verdicts using the current Pi ValidationService.');