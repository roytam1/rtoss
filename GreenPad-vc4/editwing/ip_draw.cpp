#include "stdafx.h"
#include "ip_view.h"
using namespace editwing;
using namespace editwing::view;



//=========================================================================
//---- ip_draw.cpp   描画・他
//
//		折り返しとか色とかを考慮しつつ、実際に描画処理を
//		行うのがここ。あとメッセージディスパッチャなども
//		ついでにこのファイルに。^^;
//
//---- ip_text.cpp   文字列操作・他
//---- ip_parse.cpp  キーワード解析
//---- ip_wrap.cpp   折り返し
//---- ip_scroll.cpp スクロール
//---- ip_cursor.cpp カーソルコントロール
//=========================================================================



//-------------------------------------------------------------------------
// Viewの初期化・解放
//-------------------------------------------------------------------------

View::ClsName
	View::className_ = TEXT("EditWing View");

View::View( doc::Document& d, HWND wnd )
	: WndImpl( className_, WS_CHILD|WS_VISIBLE|WS_VSCROLL|WS_HSCROLL )
	, doc_   ( d.impl() )
{
	static bool ClassRegistered = false;
	if( !ClassRegistered )
	{
		// 初回構築時のみ、クラス登録を行う
		ClassRegistered = true;
#if !defined(TARGET_VER) || TARGET_VER>350
		WNDCLASSEX wc    = {0};
#else
		WNDCLASS wc    = {0};
#endif
		wc.lpszClassName = className_;
		wc.style         = CS_DBLCLKS;
		wc.hCursor       = app().LoadOemCursor( IDC_IBEAM );
		wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

		// GlobalIMEを有効にする
		ATOM a = WndImpl::Register( &wc );
		ime().FilterWindows( &a, 1 );
	}

	// 窓作成
	Create( NULL, wnd );
}

View::~View()
{
	// 窓破棄
	Destroy();
}

void View::on_create( CREATESTRUCT* cs )
{
	impl_ = new ViewImpl( *this, doc_ );
	doc_.AddHandler( this );
}

void View::on_destroy()
{
	doc_.DelHandler( this );
	impl_ = NULL;
}



//-------------------------------------------------------------------------
// サブオブジェクトにそのまま回す
//-------------------------------------------------------------------------

void View::SetWrapType( int wt )
	{ impl_->SetWrapType( wt ); }

void View::ShowLineNo( bool show )
	{ impl_->ShowLineNo( show ); }

void View::SetFont( const VConfig& vc )
	{ impl_->SetFont( vc ); }

void View::on_keyword_change()
	{ ::InvalidateRect( hwnd(), NULL, FALSE ); }

void View::on_text_update
  ( const DPos& s, const DPos& e, const DPos& e2, bool bAft, bool mCur )
	{ impl_->on_text_update( s, e, e2, bAft, mCur ); }

Cursor& View::cur()
	{ return impl_->cur(); }

LRESULT View::on_message( UINT msg, WPARAM wp, LPARAM lp )
{
	// While a file is loading the view info is stale. Paints are
	// still handled (as no-ops, see on_paint), a resize is deferred,
	// and everything else is dropped. Win32s-safe: no threads.
	if( impl_->isBusy() )
	{
		if( msg == WM_SIZE )
			{ impl_->deferResize( LOWORD(lp), HIWORD(lp) ); return 0; }
		switch( msg )
		{
		case WM_PAINT:
		case WM_SETFOCUS:
		case WM_KILLFOCUS:
			break;
		default:
			return 0;
		}
	}
	switch( msg )
	{
	case WM_PAINT:{
		PAINTSTRUCT ps;
		::BeginPaint( hwnd(), &ps );
		impl_->on_paint( ps );
		::EndPaint( hwnd(), &ps );
		}break;

	case WM_SIZE:
		impl_->on_view_resize( LOWORD(lp), HIWORD(lp) );
		break;

	case WM_HSCROLL:
		impl_->on_hscroll( LOWORD(wp), HIWORD(wp) );
		break;

	case WM_VSCROLL:
		impl_->on_vscroll( LOWORD(wp), HIWORD(wp) );
		break;

	case WM_MOUSEWHEEL:
		impl_->on_wheel( HIWORD(wp) );
		break;

	case 0x020E: //WM_MOUSEHWHEEL
		impl_->on_hwheel( (short)HIWORD(wp) );
		break;

	case WM_SETFOCUS:
		cur().on_setfocus();
		break;

	case WM_KILLFOCUS:
		cur().on_killfocus();
		break;

	case WM_TIMER:
		cur().on_timer();
		break;

	case WM_KEYDOWN:
		cur().on_keydown( (int)wp, lp );
		break;

	case WM_CHAR:
		cur().on_char( (TCHAR)wp );
		break;

	case WM_LBUTTONDOWN:
		cur().on_lbutton_down( LOWORD(lp), HIWORD(lp), (wp&MK_SHIFT)!=0 );
		break;

	case WM_LBUTTONUP:
		cur().on_lbutton_up( LOWORD(lp), HIWORD(lp) );
		break;

	case WM_LBUTTONDBLCLK:
		cur().on_lbutton_dbl( LOWORD(lp), HIWORD(lp) );
		break;

	case WM_MOUSEMOVE:
		cur().on_mouse_move( LOWORD(lp), HIWORD(lp), wp );
		break;

	case WM_CONTEXTMENU:
		if( LOWORD(lp) == 0xFFFF && HIWORD(lp) == 0xFFFF) 
		{ // User pressed the MENU KEY, use caret pos as lp.
			POINT pt;
			::GetCaretPos(&pt);
			ClientToScreen(hwnd(), &pt);
			lp = MAKELPARAM(pt.x+1, pt.y+impl().fnt().H()/2);
		}
		if( !cur().on_contextmenu( LOWORD(lp), HIWORD(lp) ) )
			return WndImpl::on_message( msg, wp, lp );
		break;

	case WM_IME_REQUEST:
		switch( wp )
		{
		case IMR_RECONVERTSTRING:
			return cur().on_ime_reconvertstring(
				reinterpret_cast<RECONVERTSTRING*>(lp) );
		case IMR_CONFIRMRECONVERTSTRING:
			return cur().on_ime_confirmreconvertstring(
				reinterpret_cast<RECONVERTSTRING*>(lp) );
		}
		break;

	case WM_IME_STARTCOMPOSITION:
		cur().on_ime_composition( 0 );
		return WndImpl::on_message( msg, wp, lp );

	case WM_IME_COMPOSITION:
		cur().on_ime_composition( lp );
		if( lp&GCS_RESULTSTR )
			break;
		// fall through...

	default:
		return WndImpl::on_message( msg, wp, lp );
	}
	return 0;
}



//-------------------------------------------------------------------------
// 線を引くとか四角く塗るとか、そーいう基本的な処理
//-------------------------------------------------------------------------

Painter::Painter( HWND hwnd, const VConfig& vc )
	: hwnd_      ( hwnd )
	, dc_        ( ::GetDC(hwnd) )
	, cdc_       ( ::CreateCompatibleDC( dc_ ) )
	, font_      ( ::CreateFontIndirect( &vc.font ) )
	, pen_       ( ::CreatePen( PS_SOLID, 0, vc.color[CTL] ) )
	, brush_     ( ::CreateSolidBrush( vc.color[BG] ) )
	, widthTable_( new int[65536] )
	, dx_        ( NULL )
	, dxCap_     ( 0 )
	, useDx_     ( app().isNT() || !::GetSystemMetrics(SM_DBCSENABLED) )
{
	// Release the DC that was captured just to make cdc_.
	::ReleaseDC( NULL, dc_ ); dc_ = NULL;

	// 制御文字を描画するか否か？のフラグを記憶,
	// Whether to draw control characters or not? flag is stored.
	for( int i=0; i<countof(scDraw_); ++i )
		scDraw_[i] = vc.sc[i];

	// 文字色を記憶
	for( int i=0; i<countof(colorTable_); ++i )
		colorTable_[i] = vc.color[i];
		colorTable_[3] = vc.color[CMT];

	// DCにセット, Setup a Compatible Device Context (CDC)
	::SelectObject( cdc_, font_  );
	::SelectObject( cdc_, pen_   );
	::SelectObject( cdc_, brush_ );
	::SetBkMode(    cdc_, TRANSPARENT );
	::SetMapMode(   cdc_, MM_TEXT );

	// 文字幅テーブル初期化（ASCII範囲の文字以外は遅延処理）
	memFF( widthTable_, 65536*sizeof(int) );
#ifdef WIN32S
	::GetCharWidthA( cdc_, ' ', '~', widthTable_+' ' );
#else
	for( unicode ch=L' '; ch<=L'~'; ++ch )
		widthTable_[ ch ] = CharWidth( ch );
#endif
	widthTable_[L'\t'] = NZero(W() * Max(1,vc.tabstep));
	// 下位サロゲートは文字幅ゼロ
	mem00( widthTable_+0xDC00, (0xE000 - 0xDC00)*sizeof(int) );

	// 数字の最大幅を計算
	figWidth_ = 0;
	for( unicode ch=L'0'; ch<=L'9'; ++ch )
		if( figWidth_ < widthTable_[ch] )
			figWidth_ = widthTable_[ch];

	// 高さの情報
	TEXTMETRIC met;
	::GetTextMetrics( cdc_, &met );
	height_ = met.tmHeight;

	// LOGFONT
	::GetObject( font_, sizeof(LOGFONT), &logfont_ );
}

void Painter::SetupDC(HDC hdc)
{
	//Setup Device Context (DC)
	dc_ = hdc;
	oldfont_ =   (HFONT)::SelectObject( dc_, font_  );
	oldpen_ =     (HPEN)::SelectObject( dc_, pen_   );
	oldbrush_ = (HBRUSH)::SelectObject( dc_, brush_ );
	::SetBkMode(    dc_, TRANSPARENT );
	::SetMapMode(   dc_, MM_TEXT );
}
void Painter::RestoreDC()
{
	// Restore the old fonts for DC.
	// In theory it is not required to restore the old fonts
	// because EndPaint is supposed to do it, but I rather be safe than sorry
	// Plus drmermory complains otherwise.
	// I think it is quite negligible in painting time anyway.
	::SelectObject( dc_, oldfont_ );
	::SelectObject( dc_, oldpen_ );
	::SelectObject( dc_, oldbrush_ );
	// Zero out dc_ to be sure we are not going to use it later by mistake.
	dc_ = NULL;
}

Painter::~Painter()
{
	// 適当な別オブジェクトをくっつけて自分を解放する
	::SelectObject( cdc_, ::GetStockObject( OEM_FIXED_FONT ) );
	::SelectObject( cdc_, ::GetStockObject( BLACK_PEN ) );
	::SelectObject( cdc_, ::GetStockObject( WHITE_BRUSH ) );
	::DeleteDC( cdc_ ); // Delete compatible DC

	::DeleteObject( font_ );
	::DeleteObject( pen_ );
	::DeleteObject( brush_ );
	delete [] dx_;
	delete [] widthTable_;
}

// Width of one character, as TextOut() really advances it.
// GetCharWidthW() can report a different value (e.g. control codes in
// a DBCS font).  The width table must match the drawn run, otherwise
// runs drawn per character (fills, highlight, caret) drift away from
// runs drawn as a string.
int Painter::CharWidth( unicode ch ) const
{
#ifdef WIN32S
	int w = -1;
	if(ch > 0x100)
	{
		::GetCharWidthA( cdc_, 'x', 'x', &w );
		w *= 2;
	}
	else
	{
		::GetCharWidthA( cdc_, ch, ch, &w );
	}
	return (w == -1 ? 0 : w);
#else
	SIZE sz;
	if( ::GetTextExtentPoint32W( cdc_, &ch, 1, &sz ) )
		return sz.cx;
	int w = -1;
	if( ::GetCharWidthW( cdc_, ch, ch, &w ) )
		return w;
	return 0;
#endif
}

inline void Painter::CharOut( unicode ch, int x, int y )
{
#ifdef WIN32S
	DWORD dwNum;
	char psText[16]; // Buffer for a SINGLE multibyte character
	if(dwNum = WideCharToMultiByte(CP_ACP,0, &ch,1, psText,countof(psText), NULL,NULL))
		::TextOutA( dc_, x, y, psText, dwNum );
#else
	::TextOutW( dc_, x, y, &ch, 1 );
#endif
}

inline void Painter::StringOut
	( const unicode* str, int len, int x, int y )
{
#ifdef WIN32S
	DWORD dwNum;
	char psTXT1K[1024];
	char *psText = psTXT1K;
	if(!len) return;
	// 1st try to convert to ANSI with a small stack buffer...
	dwNum = WideCharToMultiByte(CP_ACP,0, str,len, psText,countof(psTXT1K), NULL,NULL);
	if( !dwNum )
	{
		if (::GetLastError() == ERROR_INSUFFICIENT_BUFFER)
		{	// If the small buffer failed, then properly allocate buffer.
			// This happens verty rarely because token length is typically
			// a single word, hence less than 128chars.
			dwNum = ::WideCharToMultiByte(CP_ACP,0, str,len, NULL,0, NULL,NULL);
			if (dwNum)
			{
				psText = new char[dwNum]; if( !psText ) return;
				dwNum = ::WideCharToMultiByte(CP_ACP,0 ,str,len ,psText,dwNum ,NULL,NULL);
			}
		}
	}
	::TextOutA( dc_, x, y, psText, dwNum );

	if (psText != psTXT1K)
		delete []psText;
#else
	// Draw the run in one call, but pass the width table's advances
	// so GDI does not use its own.  Those can differ (control codes,
	// glyphs missing from the font), which made a run drawn as one
	// string drift away from runs drawn per character.
	if( len > 0 )
	{
		bool surrogate = false;
		for( int i=0; i<len; ++i )
			if( isHighSurrogate(str[i]) )
				{ surrogate = true; break; }
		if( !surrogate && useDx_ )
		{
			if( dxCap_ < len )
			{
				delete [] dx_;
				dx_ = new int[len];
				dxCap_ = dx_ ? len : 0;
			}
			if( dx_ )
			{
				for( int i=0; i<len; ++i )
					dx_[i] = W( str+i );
				::ExtTextOutW( dc_, x, y, 0, NULL, str, len, dx_ );
				return;
			}
		}
	}
	// If unicode text is not 2bytes-aligned then TextOutW can randomly fail
	// To avoid this we must be careful in the Line class...
	::TextOutW( dc_, x, y, str, len );
#endif
}

inline void Painter::SetColor( int i )
{
	::SetTextColor( dc_, colorTable_[i] );
}

inline void Painter::Fill( const RECT& rc )
{
	::FillRect( dc_, &rc, brush_ );
}

inline void Painter::Invert( const RECT& rc )
{
	::InvertRect( dc_, &rc );
}

inline void Painter::DrawLine( int x1, int y1, int x2, int y2 )
{
	::MoveToEx( dc_, x1, y1, NULL );
	::LineTo( dc_, x2, y2 );
}

inline void Painter::SetClip( const RECT& rc )
{
	::IntersectClipRect( dc_, rc.left, rc.top, rc.right, rc.bottom );
}

inline void Painter::ClearClip()
{
	::SelectClipRgn( dc_, NULL );
}

void Painter::DrawHSP( int x, int y, int times )
{
	// 半角スペース記号(ホチキスの芯型)を描く
	const int w=Wc(L' '), h=H();
	POINT pt[4] = {
		{ x    , y+h-4 },
		{ x    , y+h-2 },
		{ x+w-3, y+h-2 },
		{ x+w-3, y+h-5 }
	};
	while( times-- )
	{
		if( 0 <= pt[3].x )
			::Polyline( dc_, pt, countof(pt) );
		pt[0].x += w;
		pt[1].x += w;
		pt[2].x += w;
		pt[3].x += w;
	}
}

void Painter::DrawZSP( int x, int y, int times )
{
	// 全角スペース記号(平たい四角)を描く
	const int w=Wc(0x3000/*L'　'*/), h=H();
	POINT pt[4] = {
		{ x    , y+h-4 },
		{ x    , y+h-2 },
		{ x+w-3, y+h-2 },
		{ x+w-3, y+h-4 }
	};
	while( times-- )
	{
		if( 0 <= pt[3].x )
			::Polygon( dc_, pt, countof(pt) );
		pt[0].x += w;
		pt[1].x += w;
		pt[2].x += w;
		pt[3].x += w;
	}
}



//-------------------------------------------------------------------------
// 再描画したい範囲を Invalidate する。
//-------------------------------------------------------------------------

void ViewImpl::ReDraw( ReDrawType r, const DPos* s )
{
	// まずスクロールバーを更新
	UpdateScrollBar();

	switch( r )
	{
	case ALL: // 全画面

		::InvalidateRect( hwnd_, NULL, FALSE );
		break;

	case LNAREA: // 行番号表示域のみ

		if( lna() > 0 )
		{
			RECT rc = { 0, 0, lna(), bottom() };
			::InvalidateRect( hwnd_, &rc, FALSE );
		}
		break;

	case LINE: // 指定した行の後半
	case AFTER: // 指定した行以下全部

		{
			DPos st = ( s->ad==0 ? *s : doc_.leftOf(*s,true) );
			InvalidateView( st, r==AFTER );
		}
	}
}



//-------------------------------------------------------------------------
// WM_PAINTハンドラ
//-------------------------------------------------------------------------

void ViewImpl::on_paint( const PAINTSTRUCT& ps )
{
	// While loading, keep the old pixels (Begin/EndPaint in the
	// caller still validate the region).
	if( doc_.isBusy() )
		return;
	// 描画範囲の情報を詳しく取得, Obtain detailed information about the drawing area
	Painter& p = cvs_.getPainter();
	p.SetupDC( ps.hdc );
	VDrawInfo v( ps.rcPaint );
	GetDrawPosInfo( v );

	if( ps.rcPaint.right <= lna()  )
	{
		// case A: 行番号表示域のみ更新
		DrawLNA( v, p );
	}
	else if( lna() <= ps.rcPaint.left )
	{
		// case B: テキスト表示域のみ更新
		DrawTXT( v, p );
	}
	else
	{
		// case C: 両方更新
		DrawLNA( v, p );
		p.SetClip( cvs_.zone() );
		DrawTXT( v, p );
		p.ClearClip();
	}
	p.RestoreDC();
}



//-------------------------------------------------------------------------
// 行番号ゾーン描画
//-------------------------------------------------------------------------

	//
	// 文字列のまま足し算を行うルーチン
	//
	struct strint {
		strint( ulong num ) {
			int i=11;
			while( num ) digit[--i] = (unicode)(L'0'+(num%10)), num/=10;
			while(  i  ) digit[--i] = L' ';
		}
		void operator++() {
			int i=10;
			do
				if( digit[i] == L'9' )
					digit[i] = L'0';
				else
					{ ++digit[i]; return; }
			while( digit[--i] != L' ' );
			digit[i] = L'1';
		}
		void Output( Painter& f, int x, int y ) {
			for( unicode* p=digit+10; *p!=L' '; --p,x-=f.F() )
				f.CharOut( *p, x, y );
		}
		unicode digit[11];
	};

void ViewImpl::DrawLNA( const VDrawInfo& v, Painter& p )
{
	// 背面消去
	RECT rc = { v.rc.left, v.rc.top, lna(), v.rc.bottom };
	p.Fill( rc );

	if( v.rc.top < v.YMAX )
	{
		// 境界線表示
		int line = lna() - p.F()/2;
		p.DrawLine( line, v.rc.top, line, v.YMAX );
		p.SetColor( LN );

		// 行番号表示
		strint n = v.TLMIN+1;
		int    y = v.YMIN;
		int edge = lna() - p.F()*2;
		for( ulong i=v.TLMIN; y<v.YMAX; ++i,++n )
		{
			n.Output( p, edge, y );
			y += p.H() * rln(i);
		}
	}
}



//-------------------------------------------------------------------------
// テキスト描画
//-------------------------------------------------------------------------

inline void ViewImpl::Inv( int y, int xb, int xe, Painter& p )
{
	RECT rc = {
		Max( left(),  xb ), y,
		Min( right(), xe ), y+p.H()-1
	};
	p.Invert( rc );
}

void ViewImpl::DrawTXT( const VDrawInfo& v, Painter& p )
{
	// 定数１
//	const int   TAB = p.T();
	const int     H = p.H();
	const ulong TLM = doc_.tln()-1;

	// 作業用変数１
	RECT  a = { 0, v.YMIN, 0, v.YMIN+p.H() };
	int clr = -1;
	register int   x, x2;
	register ulong i, i2;

	// 論理行単位のLoop
	for( ulong tl=v.TLMIN; a.top<v.YMAX; ++tl )
	{
		// 定数２
		const unicode* str = doc_.tl(tl);
		const uchar*   flg = doc_.pl(tl);
		const int rYMAX = Min( v.YMAX, (int)(a.top+rln(tl)*H) );

		// 作業用変数２
		ulong stt=0, end, t, n;

		ulong rl=0;
		if( a.top <= -H )
		{	// Skip all warp lines that are outside the view.
			rl = (-a.top)/H - 1;
			a.top    += H * rl;
			a.bottom += H * rl;
			stt = end = rlend(tl,rl);
		}

		// 表示行単位のLoop
		for( ; a.top<rYMAX; ++rl,a.top+=H,a.bottom+=H,stt=end )
		{
			// 作業用変数３
			end = rlend(tl,rl);
			if( a.bottom<=v.YMIN )
				continue;

			// テキストデータ描画
			for( x2=x=0,i2=i=stt; x<=v.XMAX && i<end; x=x2,i=i2 )
			{
				// n := 次のTokenの頭
				t = (flg[i]>>5);
				n = i + t;
				if( n >= end )
					n = end;
				else if( t==7 || t==0 )
					while( n<end && (flg[n]>>5)==0 )
						++n;

				// Merge following same-color plain-text tokens into
				// this draw call. Tab/space/U+3000 runs keep their own
				// drawing, and color changes still split. Pixels are
				// identical, GDI calls much fewer on long lines.
				if( str[i]!=L'\t' && str[i]!=L' ' && str[i]!=0x3000 )
				{
					ulong nn;
					bool hsp = p.sc(scHSP);
					bool zsp = p.sc(scZSP);
					while( n<end )
					{
						if( str[n]==L'\t' )
							break;
						if( str[n]==L' ' && hsp )
							break;
						if( str[n]==0x3000 && zsp )
							break;
						if( (flg[n]&3) != (flg[i]&3) )
							break;
						t = (flg[n]>>5);
						nn = n + t;
						if( nn >= end )
							{ n = end; break; }
						if( t==7 || t==0 )
							while( nn<end && (flg[nn]>>5)==0 )
								++nn;
						n = nn;
					}
				}

				// x2, i2 := このTokenの右端
				i2 ++;
				x2 = (str[i]==L'\t' ? p.nextTab(x2) : x2+p.W(&str[i]));
			//	if( x2 <= v.XMIN )
			//		x=x2, i=i2;
				while( i2<n && x2<=v.XMAX )
					x2 += p.W( &str[i2++] );

				// 再描画すべき範囲と重なっていない
				if( x2<=v.XMIN )
					continue;

				// x, i := このトークンの左端
				unicode first = str[i];
				ulong i0 = i;
				if( x<v.XMIN )
				{
					// tabの分が戻りすぎ？
					x = x2, i = i2;
					while( v.XMIN<x && i>i0 )
						x -= p.W( &str[--i] );
				}

				// 背景塗りつぶし
				a.left  = x + v.XBASE;
				a.right = x2 + v.XBASE;
				p.Fill( a );

				// 描画
				switch( first )
				{
				case L'\t':
					if( p.sc(scTAB) )
					{
						p.SetColor( clr=CTL );
						for( ; i<i2; ++i, x=p.nextTab(x) )
							p.CharOut( L'>', x+v.XBASE, a.top );
					}
					break;
				case L' ':
					if( p.sc(scHSP) )
						p.DrawHSP( x+v.XBASE, a.top, i2-i );
					break;
				case 0x3000://L'　':
					if( p.sc(scZSP) )
						p.DrawZSP( x+v.XBASE, a.top, i2-i );
					break;
				default:
					if( clr != (flg[i]&3) )
						p.SetColor( clr=(flg[i]&3) );
					p.StringOut( str+i, i2-i, x+v.XBASE, a.top );
					break;
				}
			}

			// 選択範囲だったら反転
			if( v.SYB<=a.top && a.top<=v.SYE )
				Inv( a.top, a.top==v.SYB?v.SXB:(v.XBASE),
				            a.top==v.SYE?v.SXE:(v.XBASE+x), p );

			// 行末より後ろの余白を背景色塗
			if( x<v.XMAX )
			{
				a.left = v.XBASE + Max( v.XMIN, x );
				a.right= v.XBASE + v.XMAX;
				p.Fill( a );
			}
		}

		// 行末記号描画反転
		SpecialChars sc = (tl==TLM ? scEOF : scEOL);
		if( i==doc_.len(tl) && -32768<x+v.XBASE )
		{
			if( p.sc(sc) )
			{
				static const unicode* const sstr[] = { L"[EOF]", L"/" };
				static const int slen[] = { 5, 1 };
				p.SetColor( clr=CTL );
				p.StringOut( sstr[sc], slen[sc], x+v.XBASE, a.top-H );
			}
			if( v.SYB<a.top && a.top<=v.SYE && sc==scEOL )
				Inv( a.top-H, x+v.XBASE, x+v.XBASE+p.Wc(L'/'), p );
		}
	}

	// EOF後余白を背景色塗
	if( a.top < v.rc.bottom )
	{
		a.left   = v.rc.left;
		a.right  = v.rc.right;
		a.bottom = v.rc.bottom;
		p.Fill( a );
	}
}
