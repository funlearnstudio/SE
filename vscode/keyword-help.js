const REFERENCE = {
  "make": {
    "en": "Define a function, method or Web component.",
    "zh": "宣告函式、方法或 Web 元件。參數以空格分隔，可指定參數及回傳型別；本體縮排四格。",
    "syntax": "make name a:Type -> Type",
    "se": "make add a:Int b:Int -> Int\n    give a + b\nsay add 2 3"
  },
  "give": {
    "en": "Return a value and exit the current function.",
    "zh": "回傳結果並結束目前函式。",
    "syntax": "give expression",
    "se": "make square x:Int -> Int\n    give x * x"
  },
  "say": {
    "en": "Print a value followed by a newline.",
    "zh": "輸出值並換行。",
    "syntax": "say expression",
    "se": "say \"Hello SE\""
  },
  "ask": {
    "en": "Read prompted Text, or multiple typed inputs.",
    "zh": "互動輸入，預設為文字。多值 ask 至少兩個變數。",
    "syntax": "ask prompt | ask a:Int b:Int",
    "se": "n = int ask \"Number: \"\nask a:Int b:Int"
  },
  "read": {
    "en": "Read typed standard input without a prompt.",
    "zh": "從標準輸入讀取指定型別，不印提示。",
    "syntax": "read name:Type",
    "se": "read n:Int\nread a[n]:Int"
  },
  "if": {
    "en": "Execute a block when a Bool condition is true.",
    "zh": "條件成立時執行縮排區塊，條件必須為 Bool。",
    "syntax": "if condition",
    "se": "if score >= 60\n    say \"Pass\""
  },
  "else": {
    "en": "Alternative branch after if or match; also used for try recovery.",
    "zh": "條件不成立時執行，else if 可加入條件；也可處理 try 錯誤。",
    "syntax": "else | else if condition",
    "se": "if x > 0\n    say \"positive\"\nelse\n    say \"other\""
  },
  "repeat": {
    "en": "Repeat a block a fixed integer number of times.",
    "zh": "依整數次數重複執行。",
    "syntax": "repeat count",
    "se": "repeat 3\n    say \"Hi\""
  },
  "for": {
    "en": "Iterate over a range, List, Set or Map.",
    "zh": "走訪集合或包含兩端的範圍。",
    "syntax": "for name in values",
    "se": "for i in 1..5\n    say i"
  },
  "in": {
    "en": "Introduce an iterable or test membership.",
    "zh": "指定迴圈資料來源或判斷集合成員。",
    "syntax": "value in collection",
    "se": "if 2 in [1, 2, 3]\n    say \"found\""
  },
  "while": {
    "en": "Repeat while a Bool condition is true.",
    "zh": "條件成立時反覆執行；應更新條件以免無限迴圈。",
    "syntax": "while condition",
    "se": "n = 3\nwhile n > 0\n    n -= 1"
  },
  "break": {
    "en": "Exit the innermost loop.",
    "zh": "結束最內層迴圈，不能在迴圈外使用。",
    "syntax": "break",
    "se": "for i in 1..10\n    if i == 5\n        break"
  },
  "continue": {
    "en": "Skip the remainder of the current iteration.",
    "zh": "跳過本次迭代剩餘程式，進入下一次迭代。",
    "syntax": "continue",
    "se": "for i in 1..5\n    if i == 3\n        continue\n    say i"
  },
  "use": {
    "en": "Import a standard or project module.",
    "zh": "引入函式庫。Web 的 webui/browser 已內建，不需 use。",
    "syntax": "use module",
    "se": "use math\nsay math.sqrt 9"
  },
  "type": {
    "en": "Define a user type with fields and methods.",
    "zh": "定義具有欄位與方法的自訂型別。",
    "syntax": "type Name",
    "se": "type Point\n    x = 0\n    y = 0"
  },
  "match": {
    "en": "Select a branch by matching a value.",
    "zh": "依值選擇 case 分支，else 表示其他情況。",
    "syntax": "match expression",
    "se": "match n\n    case 1\n        say \"one\"\n    else\n        say \"other\""
  },
  "case": {
    "en": "Declare one match branch.",
    "zh": "在 match 內宣告分支。",
    "syntax": "case value",
    "se": "match n\n    case 1\n        say \"one\""
  },
  "try": {
    "en": "Handle or propagate a fallible operation.",
    "zh": "處理可能失敗的操作，else err 可接收錯誤物件。",
    "syntax": "try expression | try block",
    "se": "try\n    fail \"Invalid\"\nelse err\n    say err.message"
  },
  "fail": {
    "en": "Raise a recoverable failure.",
    "zh": "以 Text 訊息產生可處理的錯誤。",
    "syntax": "fail message",
    "se": "try\n    fail \"Invalid\"\nelse err\n    say err.message"
  },
  "and": {
    "en": "Logical AND for Bool operands.",
    "zh": "兩個條件皆成立時為 true。",
    "syntax": "a and b",
    "se": "if x > 0 and x < 10\n    say x"
  },
  "or": {
    "en": "Logical OR for Bool operands.",
    "zh": "任一條件成立時為 true。",
    "syntax": "a or b",
    "se": "if x == 0 or x == 1\n    say x"
  },
  "not": {
    "en": "Negate a Bool value.",
    "zh": "反轉布林值。",
    "syntax": "not value",
    "se": "if not done\n    say \"Working\""
  },
  "true": {
    "en": "Boolean true.",
    "zh": "布林真值。",
    "syntax": "true",
    "se": "done = true"
  },
  "false": {
    "en": "Boolean false.",
    "zh": "布林假值。",
    "syntax": "false",
    "se": "done = false"
  },
  "Int": {
    "en": "Signed 64-bit integer in native SE.",
    "zh": "原生 SE 的有號 64 位元整數。",
    "syntax": "name:Int",
    "se": "make twice x:Int -> Int\n    give x * 2"
  },
  "Num": {
    "en": "Floating-point number.",
    "zh": "浮點數。",
    "syntax": "name:Num",
    "se": "make half x:Num -> Num\n    give x / 2.0"
  },
  "Text": {
    "en": "Text/string type.",
    "zh": "文字型別，常值使用雙引號。",
    "syntax": "name:Text",
    "se": "make greet name:Text\n    say \"Hello \" + name"
  },
  "Bool": {
    "en": "Boolean type.",
    "zh": "布林型別，true 或 false。",
    "syntax": "name:Bool",
    "se": "make ready flag:Bool\n    if flag\n        say \"Ready\""
  },
  "List": {
    "en": "Ordered collection with a consistent element type.",
    "zh": "有順序的集合，支援指定長度，索引從 0 開始。",
    "syntax": "List[Type] | name[n]:Type = []",
    "se": "a[5]:Int = []\na[0] = 42"
  },
  "Map": {
    "en": "Key/value collection with Text keys.",
    "zh": "鍵值集合，鍵為 Text。",
    "syntax": "Map[Text, Type]",
    "se": "data = [\"score\": 10]\nsay data[\"score\"]"
  },
  "Set": {
    "en": "Collection of unique values.",
    "zh": "不重複元素集合。",
    "syntax": "Set[Type]",
    "se": ""
  },
  "int": {
    "en": "Convert a compatible value to Int.",
    "zh": "將相容的值轉換為整數。",
    "syntax": "int value",
    "se": "n = int \"42\""
  },
  "num": {
    "en": "Convert a compatible value to Num.",
    "zh": "將相容的值轉換為浮點數。",
    "syntax": "num value",
    "se": "x = num \"3.14\""
  },
  "text": {
    "en": "Convert a value to Text; also content in Web HTML.",
    "zh": "轉成文字；在 Web HTML 中也可表示文字內容。",
    "syntax": "text value",
    "se": "s = text 42"
  },
  "bool": {
    "en": "Convert a compatible value to Bool.",
    "zh": "將相容值轉成布林值。",
    "syntax": "bool value",
    "se": "done = bool \"true\""
  },
  "html": {
    "en": "Declare HTML structure in a component.",
    "zh": "在 Web 元件內宣告網頁結構。",
    "syntax": "html",
    "se": "make Home\n    html\n        h1 \"Hello\"\npage \"/\"\n    Home"
  },
  "css": {
    "en": "Declare Web styles.",
    "zh": "定義網頁樣式，例如 border_radius 對應 border-radius。",
    "syntax": "css",
    "se": "make Card\n    html\n        p \"Hello\"\n    css\n        padding 20\n        border_radius 12\npage \"/\"\n    Card"
  },
  "js": {
    "en": "Declare browser behavior using SE syntax.",
    "zh": "使用 SE 語法宣告瀏覽器事件。",
    "syntax": "js",
    "se": "make Button\n    html\n        button \"Click\"\n    js\n        when click\n            say \"Clicked\"\npage \"/\"\n    Button"
  },
  "when": {
    "en": "Bind a browser event inside js.",
    "zh": "在 js 區塊內綁定事件。",
    "syntax": "when event",
    "se": "when click\n    webui.text \"#status\" \"Done\""
  },
  "page": {
    "en": "Register a Web route and its components.",
    "zh": "宣告網頁路由及其中的元件。",
    "syntax": "page route",
    "se": "page \"/\"\n    webui.heading \"Welcome\""
  },
  "webui": {
    "en": "Built-in Web namespace; no import required.",
    "zh": "內建 Web 前端命名空間，無需匯入。",
    "syntax": "webui.member arguments",
    "se": "page \"/\"\n    webui.heading \"Hello\"\n    webui.card \"Title\" \"Content\""
  },
  "browser": {
    "en": "Built-in browser runtime in component events.",
    "zh": "Web 元件事件中的瀏覽器 API。",
    "syntax": "browser.member arguments",
    "se": "browser.text \"#status\" \"Loaded\""
  },
  "native": {
    "en": "Embed native browser content.",
    "zh": "在 Web 區塊嵌入可信任的原生內容。",
    "syntax": "native text",
    "se": "html\n    native \"<p>Hello</p>\""
  },
  "await": {
    "en": "Await asynchronous work through async or webui.",
    "zh": "透過 async.await 或 webui.await 等待非同步結果。",
    "syntax": "async.await task | webui.await task",
    "se": "result = webui.await task"
  },
  "style": {
    "en": "Alternative Web CSS section.",
    "zh": "Web CSS 區塊的另一種寫法。",
    "syntax": "style",
    "se": "style\n    padding 12"
  },
  "integer": {
    "en": "Convert a compatible value to Int.",
    "zh": "將相容的值轉換為整數。",
    "syntax": "integer value",
    "se": "n = integer \"42\""
  },
  "double": {
    "en": "Convert a compatible value to Num.",
    "zh": "將相容的值轉換為浮點數。",
    "syntax": "double value",
    "se": "x = double \"3.14\""
  },
  "float": {
    "en": "Convert a compatible value to Num.",
    "zh": "將相容的值轉換為浮點數。",
    "syntax": "float value",
    "se": "x = float \"3.14\""
  },
  "string": {
    "en": "Convert a value to Text; also content in Web HTML.",
    "zh": "轉成文字；在 Web HTML 中也可表示文字內容。",
    "syntax": "string value",
    "se": "s = string 42"
  },
  "boolean": {
    "en": "Convert a compatible value to Bool.",
    "zh": "將相容值轉成布林值。",
    "syntax": "boolean value",
    "se": "done = boolean \"true\""
  }
};

const fence=(source)=>'```se\n'+source+'\n```';
function referenceMarkdown(name,zh=false){
  const d=REFERENCE[name];if(!d)return null;
  return [fence(d.syntax),zh?d.zh:d.en,...(d.se?['**'+(zh?'使用範例':'Example')+'**',fence(d.se)]:[])].join('\n\n');
}
function functionMarkdown(fn,zh=false){
  const params=fn.params||[];
  const sig='make '+fn.name+params.map(p=>' '+p.name+':'+(p.type||'Unknown')).join('')+' -> '+(fn.returnType||'Unknown');
  return [fence(sig),fn.doc||'',...(params.length?['**'+(zh?'參數':'Parameters')+'**',...params.map(p=>'- '+p.name+': '+(p.type||'Unknown'))]:[]),'**'+(zh?'回傳型別':'Returns')+'**: '+(fn.returnType||'Unknown')].filter(Boolean).join('\n\n');
}
function moduleMarkdown(owner,member,zh=false){
  const [name,signature,description,kind='function']=member;
  const sig=signature.startsWith(owner+'.')?signature:owner+'.'+signature;
  return [fence(sig),description,kind==='function'?(zh?'參數及使用方式依上方簽名。':'Parameters and call syntax are shown above.'): '', ['webui','browser'].includes(owner)?(zh?'Web 內建，無需匯入。':'Built into SE Web; no import required.'):'Import: '+fence('use '+owner)].filter(Boolean).join('\n\n');
}
module.exports={REFERENCE,referenceMarkdown,functionMarkdown,moduleMarkdown};
