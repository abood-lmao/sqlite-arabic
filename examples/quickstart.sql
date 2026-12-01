.load ./build/arabic
SELECT arabic_version();
CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic');
INSERT INTO docs(body) VALUES ('ذهب الطالب إلى المدرسة');
SELECT body FROM docs WHERE docs MATCH 'الى المدرسه';
SELECT arabic_normalize('القرآن');
SELECT token, start, end_offset FROM arabic_tokens('كِتاب');
