-- pandoc filter: <div class="newpage"></div> becomes a hard page break in Word
function Div(el)
  if el.classes:includes('newpage') then
    if FORMAT:match('docx') then
      return pandoc.RawBlock('openxml','<w:p><w:r><w:br w:type="page"/></w:r></w:p>')
    end
  end
end
-- with gfm input the div arrives as raw HTML
function RawBlock(el)
  if el.format:match('html') and el.text:match('class="newpage"') and FORMAT:match('docx') then
    return pandoc.RawBlock('openxml','<w:p><w:r><w:br w:type="page"/></w:r></w:p>')
  end
end
