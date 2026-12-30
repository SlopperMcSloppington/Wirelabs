// Single-owner synchronous bridge. All MLS parsing and state transitions use mls-rs.
use mls_rs::{
    client_builder::MlsConfig,
    group::{ContentType, ReceivedMessage},
    identity::{
        basic::{BasicCredential, BasicIdentityProvider},
        SigningIdentity,
    },
    CipherSuite, Client, Group, MlsMessage, MlsMessageDescription,
};
use mls_rs_crypto_rustcrypto::RustCryptoProvider;
use std::{
    panic::{catch_unwind, AssertUnwindSafe},
    ptr, slice,
};
type ResultV = Result<Vec<u8>, ()>;
type Ops = Box<dyn FnMut(u8, &[u8], usize) -> ResultV>;
pub struct Session(Ops);
fn id(s: &SigningIdentity) -> ResultV {
    let mut b = s.signature_key.as_bytes().to_vec();
    let n = s.credential.as_basic().ok_or(())?.identifier();
    if b.len() != 32 || !(1..=24).contains(&n.len()) {
        return Err(());
    }
    b.extend(n);
    Ok(b)
}
fn run<C: MlsConfig>(c: &Client<C>, state: &mut Option<Group<C>>, op: u8, x: &[u8], cap: usize) -> ResultV {
    let decode = |b: &[u8]| MlsMessage::from_bytes(b).map_err(|_| ());
    match op {
        b'H' => {
            *state = Some(c.group_builder().map_err(|_| ())?.build().map_err(|_| ())?);
            return Ok(vec![]);
        }
        b'K' => {
            return c
                .generate_key_package_message(Default::default(), Default::default(), None)
                .map_err(|_| ())?
                .to_bytes()
                .map_err(|_| ())
        }
        b'W' => {
            *state = Some(c.join_group(None, &decode(x)?, None).map_err(|_| ())?.0);
            return Ok(vec![]);
        }
        _ => (),
    }
    let g = state.as_mut().ok_or(())?;
    match op {
        b'A' => {
            let len = *x.first().ok_or(())? as usize;
            let package = x.get(len + 1..).ok_or(())?;
            if package.len() > 1024 { return Err(()); }
            let msg = decode(package)?;
            if id(msg.as_key_package().ok_or(())?.signing_identity())? != x[1..1 + len] {
                return Err(());
            }
            // Stage on a copy. Every failure, including a short FFI buffer,
            // discards the pending commit without changing the live epoch.
            let mut staged = g.clone();
            let co = staged
                .commit_builder()
                .add_member(msg)
                .map_err(|_| ())?
                .build()
                .map_err(|_| ())?;
            let commit = co.commit_message.to_bytes().map_err(|_| ())?;
            let welcome = co
                .welcome_messages
                .first()
                .ok_or(())?
                .to_bytes()
                .map_err(|_| ())?;
            if commit.len() > 30000 || welcome.len() > 30000 {
                return Err(());
            }
            let mut out = (commit.len() as u16).to_be_bytes().to_vec();
            out.extend(commit);
            out.extend(welcome);
            if out.len() > cap { return Err(()); }
            staged.apply_pending_commit().map_err(|_| ())?;
            *g = staged;
            Ok(out)
        }
        b'D' => {
            let index = g
                .roster()
                .members_iter()
                .find(|m| id(&m.signing_identity).ok().as_deref() == Some(x))
                .ok_or(())?
                .index;
            // Stage on a copy. Every failure, including a short FFI buffer,
            // discards the pending commit without changing the live epoch.
            let mut staged = g.clone();
            let co = staged
                .commit_builder()
                .remove_member(index)
                .map_err(|_| ())?
                .build()
                .map_err(|_| ())?;
            let out = co.commit_message.to_bytes().map_err(|_| ())?;
            if out.len() > 30000 { return Err(()); }
            if out.len() > cap { return Err(()); }
            staged.apply_pending_commit().map_err(|_| ())?;
            *g = staged;
            Ok(out)
        }
        b'C' => match g.process_incoming_message(decode(x)?).map_err(|_| ())? {
            ReceivedMessage::Commit(m) if m.committer == 0 && !m.is_external => Ok(vec![]),
            _ => Err(()),
        },
        b'R' => {
            let mut out = vec![];
            for m in g.roster().members_iter() {
                let i = id(&m.signing_identity)?;
                out.push(i.len() as u8);
                out.extend(i);
            }
            Ok(out)
        }
        b'E' => g
            .encrypt_application_message(x, vec![])
            .map_err(|_| ())?
            .to_bytes()
            .map_err(|_| ()),
        b'M' => {
            let packet = decode(x)?;
            if !matches!(
                packet.description(),
                MlsMessageDescription::PrivateProtocolMessage {
                    content_type: ContentType::Application,
                    ..
                }
            ) {
                return Err(());
            }
            if packet.epoch() != Some(g.current_epoch()) {
                return Ok(vec![]);
            }
            match g.process_incoming_message(packet).map_err(|_| ())? {
                ReceivedMessage::ApplicationMessage(m) => {
                    let mut data = id(&g
                        .member_at_index(m.sender_index)
                        .ok_or(())?
                        .signing_identity)?[..32]
                        .to_vec();
                    data.extend(m.data());
                    Ok(data)
                }
                _ => Err(()),
            }
        }
        _ => Err(()),
    }
}
#[no_mangle]
pub unsafe extern "C" fn room_new(sk: *const u8, name: *const u8, len: usize) -> *mut Session {
    catch_unwind(|| {
        let key = slice::from_raw_parts(sk, 64);
        let cred = BasicCredential::new(slice::from_raw_parts(name, len).to_vec());
        let si = SigningIdentity::new(cred.into_credential(), key[32..].to_vec().into());
        let client = Client::builder()
            .identity_provider(BasicIdentityProvider)
            .crypto_provider(RustCryptoProvider::new())
            .signing_identity(si, key.to_vec().into(), CipherSuite::CURVE25519_AES128)
            .build();
        let mut state = None;
        Box::into_raw(Box::new(Session(Box::new(move |op, x, cap| {
            run(&client, &mut state, op, x, cap)
        }))))
    })
    .unwrap_or(ptr::null_mut())
}
#[no_mangle]
pub unsafe extern "C" fn room_call(
    p: *mut Session,
    op: u8,
    src: *const u8,
    len: usize,
    dst: *mut u8,
    cap: usize,
) -> i32 {
    if p.is_null() {
        return -1;
    }
    catch_unwind(AssertUnwindSafe(|| {
        let v = match ((*p).0)(op, slice::from_raw_parts(src, len), cap) {
            Ok(v) if v.len() <= cap => v,
            _ => return -1,
        };
        ptr::copy_nonoverlapping(v.as_ptr(), dst, v.len());
        v.len() as i32
    }))
    .unwrap_or(-1)
}
#[no_mangle]
pub unsafe extern "C" fn room_free(p: *mut Session) {
    if !p.is_null() {
        drop(Box::from_raw(p))
    }
}
