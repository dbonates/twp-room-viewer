use adventure_core::project::BinaryDictionaryValue;
#[derive(Clone, Debug, PartialEq)]
pub enum Val {
    Dict(Vec<(String, Val)>),
    List(Vec<Val>),
    Str(String),
    Bare(String),
}

impl Val {
    pub fn from_binary(value: &BinaryDictionaryValue) -> Self {
        use BinaryDictionaryValue as B;
        match value {
            B::Null => Self::Bare("null".into()),
            B::Table(fields) => Self::Dict(
                fields
                    .iter()
                    .map(|(key, value)| {
                        (
                            String::from_utf8_lossy(key).into_owned(),
                            Self::from_binary(value),
                        )
                    })
                    .collect(),
            ),
            B::Array(items) => Self::List(items.iter().map(Self::from_binary).collect()),
            B::Text(text) => Self::Str(String::from_utf8_lossy(text).into_owned()),
            B::Integer(value) => Self::Bare(value.to_string()),
            B::Float(value) => Self::Bare(value.to_string()),
            B::Point(text) | B::Rect(text) => Self::Str((*text).to_owned()),
        }
    }

    fn get(&self, key: &str) -> Option<&Self> {
        match self {
            Self::Dict(fields) => fields.iter().find(|(name, _)| name == key).map(|(_, v)| v),
            _ => None,
        }
    }

    fn text(&self) -> Option<&str> {
        match self {
            Self::Str(text) | Self::Bare(text) => Some(text),
            _ => None,
        }
    }

    fn number(&self) -> Option<u64> {
        self.text()?.trim().parse().ok()
    }

    fn boolean(&self) -> Option<bool> {
        match self {
            Self::Bare(text) if text == "true" => Some(true),
            Self::Bare(text) if text == "false" => Some(false),
            _ => None,
        }
    }

    fn strings(&self) -> Vec<String> {
        match self {
            Self::Str(text) => vec![text.clone()],
            Self::List(items) => items
                .iter()
                .filter_map(|item| match item {
                    Self::Str(text) => Some(text.clone()),
                    _ => None,
                })
                .collect(),
            _ => Vec::new(),
        }
    }
}

/// Parse JSON or the unquoted-key GG text form. Commas count as separators.
pub fn parse_relaxed(text: &str) -> Result<Val, String> {
    let mut parser = Parser {
        bytes: text.as_bytes(),
        at: 0,
    };
    parser.skip();
    let value = if parser.peek() == Some(b'{') {
        parser.value(0)?
    } else {
        Val::Dict(parser.fields(None, 0)?)
    };
    parser.skip();
    if parser.at != parser.bytes.len() {
        return Err(format!("unexpected text at byte {}", parser.at));
    }
    Ok(value)
}

struct Parser<'a> {
    bytes: &'a [u8],
    at: usize,
}

impl Parser<'_> {
    fn peek(&self) -> Option<u8> {
        self.bytes.get(self.at).copied()
    }

    fn skip(&mut self) {
        while let Some(byte) = self.peek() {
            if byte.is_ascii_whitespace() || byte == b',' {
                self.at += 1;
            } else if self.bytes[self.at..].starts_with(b"//") {
                while self.peek().is_some_and(|byte| byte != b'\n') {
                    self.at += 1;
                }
            } else {
                break;
            }
        }
    }

    fn fields(&mut self, close: Option<u8>, depth: usize) -> Result<Vec<(String, Val)>, String> {
        let mut fields = Vec::new();
        loop {
            self.skip();
            match self.peek() {
                None if close.is_none() => return Ok(fields),
                None => return Err("unterminated table".into()),
                Some(byte) if Some(byte) == close => {
                    self.at += 1;
                    return Ok(fields);
                }
                Some(_) => {}
            }
            let key = match self.value(depth + 1)? {
                Val::Str(key) | Val::Bare(key) => key,
                _ => return Err(format!("table key expected at byte {}", self.at)),
            };
            self.skip();
            if self.peek() != Some(b':') {
                return Err(format!("':' expected at byte {}", self.at));
            }
            self.at += 1;
            self.skip();
            fields.push((key, self.value(depth + 1)?));
        }
    }

    fn value(&mut self, depth: usize) -> Result<Val, String> {
        if depth > 64 {
            return Err("dictionary nests too deeply".into());
        }
        match self.peek().ok_or("value expected")? {
            b'{' => {
                self.at += 1;
                Ok(Val::Dict(self.fields(Some(b'}'), depth)?))
            }
            b'[' => {
                self.at += 1;
                let mut items = Vec::new();
                loop {
                    self.skip();
                    match self.peek() {
                        None => return Err("unterminated list".into()),
                        Some(b']') => {
                            self.at += 1;
                            return Ok(Val::List(items));
                        }
                        Some(_) => items.push(self.value(depth + 1)?),
                    }
                }
            }
            b'"' => self.string().map(Val::Str),
            b'(' => {
                // Tuples such as `((1,1),(640,360))` stay one scalar text.
                let start = self.at;
                let mut open = 0usize;
                loop {
                    match self.peek().ok_or("unterminated tuple")? {
                        b'(' => open += 1,
                        b')' => open -= 1,
                        b'\n' => return Err("unterminated tuple".into()),
                        _ => {}
                    }
                    self.at += 1;
                    if open == 0 {
                        break;
                    }
                }
                let text = std::str::from_utf8(&self.bytes[start..self.at])
                    .map_err(|_| "invalid UTF-8".to_owned())?;
                Ok(Val::Bare(text.to_owned()))
            }
            _ => {
                let start = self.at;
                while self
                    .peek()
                    .is_some_and(|byte| !byte.is_ascii_whitespace() && !b"{}[]:,\"".contains(&byte))
                {
                    self.at += 1;
                }
                if start == self.at {
                    return Err(format!("unexpected character at byte {}", self.at));
                }
                let text = std::str::from_utf8(&self.bytes[start..self.at])
                    .map_err(|_| "invalid UTF-8".to_owned())?;
                Ok(Val::Bare(text.to_owned()))
            }
        }
    }

    fn string(&mut self) -> Result<String, String> {
        self.at += 1;
        let mut text = Vec::new();
        loop {
            let byte = self.peek().ok_or("unterminated string")?;
            self.at += 1;
            match byte {
                b'"' => break,
                b'\\' => {
                    let escaped = self.peek().ok_or("unterminated escape")?;
                    self.at += 1;
                    match escaped {
                        b'n' => text.push(b'\n'),
                        b't' => text.push(b'\t'),
                        b'r' => text.push(b'\r'),
                        b'b' => text.push(8),
                        b'f' => text.push(12),
                        b'u' => {
                            let hex = self
                                .bytes
                                .get(self.at..self.at + 4)
                                .and_then(|hex| std::str::from_utf8(hex).ok())
                                .and_then(|hex| u32::from_str_radix(hex, 16).ok())
                                .ok_or("invalid \\u escape")?;
                            self.at += 4;
                            let ch = char::from_u32(hex).unwrap_or('\u{fffd}');
                            text.extend_from_slice(ch.encode_utf8(&mut [0; 4]).as_bytes());
                        }
                        other => text.push(other),
                    }
                }
                other => text.push(other),
            }
        }
        String::from_utf8(text).map_err(|_| "invalid UTF-8 in string".to_owned())
    }
}

